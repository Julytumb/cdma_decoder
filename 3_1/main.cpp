#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <array>
#include <cmath>
#include <chrono>
#include <iomanip>

// GPS-Chipsequenz hat 1023 Chips
constexpr size_t GPS_SIGNAL_LENGTH = 1023;

// Schwellwert fuer die Peak-Erkennung
constexpr int PEAK_THRESHOLD = 600;

// Konfiguration der Registerabgriffe fuer Satelliten 1-24
struct SatelliteConfig {
    int id;
    int tap1;
    int tap2;
};

const std::array<SatelliteConfig, 24> SATELLITES = {{
    { 1, 2,  6}, { 2, 3,  7}, { 3, 4,  8}, { 4, 5,  9},
    { 5, 1,  9}, { 6, 2, 10}, { 7, 1,  8}, { 8, 2,  9},
    { 9, 3, 10}, {10, 2,  3}, {11, 3,  4}, {12, 5,  6},
    {13, 6,  7}, {14, 7,  8}, {15, 8,  9}, {16, 9, 10},
    {17, 1,  4}, {18, 2,  5}, {19, 3,  6}, {20, 4,  7},
    {21, 5,  8}, {22, 6,  9}, {23, 1,  3}, {24, 4,  6}
}};

// Einlesen
bool readSignalFromFile(const std::string& filename, std::vector<int>& signal) {
    std::ifstream file(filename);
    if (!file.is_open()) {
        std::cerr << "Fehler: Datei '" << filename << "' konnte nicht geoeffnet werden.\n";
        return false;
    }

    signal.clear();
    int value = 0;
    while (file >> value) {
        signal.push_back(value);
    }

    return (signal.size() == GPS_SIGNAL_LENGTH);
}

// Gold-Code-Generator ueber zwei 10-Bit LFSRs (G1 und G2)
std::vector<int> generateGoldCode(int tap1, int tap2) {
    std::vector<int> code;
    code.reserve(GPS_SIGNAL_LENGTH);

    // 10-Bit Register mit 1 initialisiert (Index 1..10)
    std::array<int, 11> g1;
    std::array<int, 11> g2;
    g1.fill(1);
    g2.fill(1);

    for (size_t step = 0; step < GPS_SIGNAL_LENGTH; ++step) {
        // Ausgangs-Chip berechnen
        int g1_out = g1[10];
        int g2_out = g2[tap1] ^ g2[tap2];
        code.push_back(g1_out ^ g2_out);

        // Rueckkopplung/Feedback
        int f1 = g1[3] ^ g1[10];
        int f2 = g2[2] ^ g2[3] ^ g2[6] ^ g2[8] ^ g2[9] ^ g2[10];

        // Register nach rechts schieben
        for (int i = 10; i > 1; --i) {
            g1[i] = g1[i - 1];
            g2[i] = g2[i - 1];
        }
        g1[1] = f1;
        g2[1] = f2;
    }

    return code;
}

int main(int argc, char* argv[]) {
    using Clock = std::chrono::steady_clock;

    if (argc < 2) {
        std::cerr << "Aufruf: " << argv[0] << " <dateiname>\n";
        return 1;
    }

    auto tReadStart = Clock::now();
    std::vector<int> sumSignal;
    if (!readSignalFromFile(argv[1], sumSignal)) {
        std::cerr << "Fehler beim Einlesen des Summensignals.\n";
        return 1;
    }
    auto tReadEnd = Clock::now();

    std::chrono::nanoseconds goldCodeTime{0};
    std::chrono::nanoseconds correlationTime{0};

    auto tDecodeStart = Clock::now();

    for (const auto& sat : SATELLITES) {
        auto tGoldStart = Clock::now();
        std::vector<int> code = generateGoldCode(sat.tap1, sat.tap2);
        auto tGoldEnd = Clock::now();
        goldCodeTime += std::chrono::duration_cast<std::chrono::nanoseconds>(tGoldEnd - tGoldStart);

        // Code bipolar darstellen: 0 -> -1, 1 -> +1
        std::vector<int> bipolarCode(GPS_SIGNAL_LENGTH);
        for (size_t i = 0; i < GPS_SIGNAL_LENGTH; ++i) {
            bipolarCode[i] = (code[i] == 1) ? 1 : -1;
        }

        // Zirkulaere Kreuzkorrelation (mit Modulo)
        auto tCorrStart = Clock::now();
        int detectedBit = -1;
        size_t detectedDelta = 0;

        for (size_t delta = 0; delta < GPS_SIGNAL_LENGTH; ++delta) {
            int correlation = 0;
            for (size_t i = 0; i < GPS_SIGNAL_LENGTH; ++i) {
                correlation += sumSignal[(delta + i) % GPS_SIGNAL_LENGTH] * bipolarCode[i];
            }

            if (std::abs(correlation) > PEAK_THRESHOLD) {
                detectedBit = (correlation > 0) ? 1 : 0;
                detectedDelta = delta;
            }
        }
        auto tCorrEnd = Clock::now();
        correlationTime += std::chrono::duration_cast<std::chrono::nanoseconds>(tCorrEnd - tCorrStart);

        if (detectedBit != -1) {
            std::cout << "Satellite " << sat.id
                      << " has sent bit " << detectedBit
                      << " (delta = " << detectedDelta << ")\n";
        }
    }

    auto tDecodeEnd = Clock::now();

    auto readUs = std::chrono::duration<double, std::micro>(tReadEnd - tReadStart).count();
    auto goldUs = std::chrono::duration<double, std::micro>(goldCodeTime).count();
    auto corrUs = std::chrono::duration<double, std::micro>(correlationTime).count();
    auto totalUs = std::chrono::duration<double, std::micro>(tDecodeEnd - tDecodeStart).count();

    std::cout << std::fixed << std::setprecision(2);
    std::cout << "\n--- Laufzeitmessung (C++ unoptimiert / Modulo) ---\n";
    std::cout << "Datei einlesen:      " << readUs << " us\n";
    std::cout << "Gold-Code gesamt:    " << goldUs << " us\n";
    std::cout << "Kreuzkorrelation:    " << corrUs << " us\n";
    std::cout << "Dekodierung gesamt:  " << totalUs << " us (" << totalUs / 1000.0 << " ms)\n";

    return 0;
}