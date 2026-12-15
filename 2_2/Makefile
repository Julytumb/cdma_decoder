CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2
TARGET = cdma_decoder
DATA = gps_data.txt

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET) $(DATA)

clean:
	rm -f $(TARGET)