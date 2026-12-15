#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* GPS-Chipsequenz hat 1023 Chips */
#define GPS_SIGNAL_LENGTH 1023U

/* Schwellwert fuer die Peak-Erkennung */
#define PEAK_THRESHOLD 600

/* Anzahl der Satelliten */
#define NUM_SATELLITES 24U

/* Konfiguration der Registerabgriffe fuer Satelliten 1-24 */
typedef struct {
    int id;
    int tap1;
    int tap2;
} SatelliteConfig;

static const SatelliteConfig SATELLITES[NUM_SATELLITES] = {
    { 1, 2,  6}, { 2, 3,  7}, { 3, 4,  8}, { 4, 5,  9},
    { 5, 1,  9}, { 6, 2, 10}, { 7, 1,  8}, { 8, 2,  9},
    { 9, 3, 10}, {10, 2,  3}, {11, 3,  4}, {12, 5,  6},
    {13, 6,  7}, {14, 7,  8}, {15, 8,  9}, {16, 9, 10},
    {17, 1,  4}, {18, 2,  5}, {19, 3,  6}, {20, 4,  7},
    {21, 5,  8}, {22, 6,  9}, {23, 1,  3}, {24, 4,  6}
};

/* Hilfsfunktion: Differenz zweier timespec-Werte in Mikrosekunden */
static double elapsed_us(struct timespec start, struct timespec end) {
    double sec = (double)(end.tv_sec - start.tv_sec);
    double nsec = (double)(end.tv_nsec - start.tv_nsec);
    return sec * 1e6 + nsec / 1e3;
}

/* Einlesen */
static int read_signal_from_file(const char *filename, int signal[GPS_SIGNAL_LENGTH]) {
    FILE *file = fopen(filename, "r");
    if (!file) {
        fprintf(stderr, "Fehler: Datei '%s' konnte nicht geoeffnet werden.\n", filename);
        return 0;
    }

    size_t count = 0;
    int value = 0;
    while (fscanf(file, "%d", &value) == 1) {
        if (count < GPS_SIGNAL_LENGTH) {
            signal[count] = value;
        }
        ++count;
    }

    fclose(file);
    return (count == GPS_SIGNAL_LENGTH) ? 1 : 0;
}

/* Gold-Code-Generator ueber zwei 10-Bit LFSRs (G1 und G2) */
static void generate_gold_code(int tap1, int tap2, int code[GPS_SIGNAL_LENGTH]) {
    /* 10-Bit Register mit 1 initialisiert (Index 1..10) */
    int g1[11];
    int g2[11];
    for (int i = 0; i < 11; ++i) {
        g1[i] = 1;
        g2[i] = 1;
    }

    for (size_t step = 0; step < GPS_SIGNAL_LENGTH; ++step) {
        /* Ausgangs-Chip berechnen */
        int g1_out = g1[10];
        int g2_out = g2[tap1] ^ g2[tap2];
        code[step] = g1_out ^ g2_out;

        /* Rueckkopplung/Feedback */
        int f1 = g1[3] ^ g1[10];
        int f2 = g2[2] ^ g2[3] ^ g2[6] ^ g2[8] ^ g2[9] ^ g2[10];

        /* Register nach rechts schieben */
        for (int i = 10; i > 1; --i) {
            g1[i] = g1[i - 1];
            g2[i] = g2[i - 1];
        }
        g1[1] = f1;
        g2[1] = f2;
    }
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Aufruf: %s <dateiname>\n", argv[0]);
        return 1;
    }

    struct timespec t_read_start, t_read_end;
    clock_gettime(CLOCK_MONOTONIC, &t_read_start);

    int sum_signal[GPS_SIGNAL_LENGTH];
    if (!read_signal_from_file(argv[1], sum_signal)) {
        fprintf(stderr, "Fehler beim Einlesen des Summensignals.\n");
        return 1;
    }

    clock_gettime(CLOCK_MONOTONIC, &t_read_end);

    double gold_code_us = 0.0;
    double correlation_us = 0.0;

    struct timespec t_decode_start, t_decode_end;
    clock_gettime(CLOCK_MONOTONIC, &t_decode_start);

    int code[GPS_SIGNAL_LENGTH];
    int bipolar_code[GPS_SIGNAL_LENGTH];

    for (size_t s = 0; s < NUM_SATELLITES; ++s) {
        const SatelliteConfig *sat = &SATELLITES[s];

        struct timespec t_gold_start, t_gold_end;
        clock_gettime(CLOCK_MONOTONIC, &t_gold_start);
        generate_gold_code(sat->tap1, sat->tap2, code);
        clock_gettime(CLOCK_MONOTONIC, &t_gold_end);
        gold_code_us += elapsed_us(t_gold_start, t_gold_end);

        /* Code bipolar darstellen: 0 -> -1, 1 -> +1 */
        for (size_t i = 0; i < GPS_SIGNAL_LENGTH; ++i) {
            bipolar_code[i] = (code[i] == 1) ? 1 : -1;
        }

        /* Zirkulaere Kreuzkorrelation ohne Modulo und ohne Datenstruktur-Rotation */
        struct timespec t_corr_start, t_corr_end;
        clock_gettime(CLOCK_MONOTONIC, &t_corr_start);

        int detected_bit = -1;
        size_t detected_delta = 0;

        for (size_t delta = 0; delta < GPS_SIGNAL_LENGTH; ++delta) {
            int correlation = 0;
            size_t idx = delta;

            for (size_t i = 0; i < GPS_SIGNAL_LENGTH; ++i) {
                correlation += sum_signal[idx] * bipolar_code[i];
                ++idx;
                if (idx == GPS_SIGNAL_LENGTH) {
                    idx = 0;
                }
            }

            /* Formatierung bei erkanntem Peak */
            int abs_corr = (correlation < 0) ? -correlation : correlation;
            if (abs_corr > PEAK_THRESHOLD) {
                detected_bit = (correlation > 0) ? 1 : 0;
                detected_delta = delta;
            }
        }

        clock_gettime(CLOCK_MONOTONIC, &t_corr_end);
        correlation_us += elapsed_us(t_corr_start, t_corr_end);

        if (detected_bit != -1) {
            printf("Satellite %d has sent bit %d (delta = %zu)\n",
                   sat->id, detected_bit, detected_delta);
        }
    }

    clock_gettime(CLOCK_MONOTONIC, &t_decode_end);

    double read_us = elapsed_us(t_read_start, t_read_end);
    double total_us = elapsed_us(t_decode_start, t_decode_end);

    printf("\n--- Laufzeitmessung (C-Variante) ---\n");
    printf("Datei einlesen:      %.2f us\n", read_us);
    printf("Gold-Code gesamt:    %.2f us\n", gold_code_us);
    printf("Kreuzkorrelation:    %.2f us\n", correlation_us);
    printf("Dekodierung gesamt:  %.2f us (%.4f ms)\n", total_us, total_us / 1000.0);

    return 0;
}