CC = gcc
OPT ?= 2
CFLAGS = -std=c11 -Wall -Wextra -O$(OPT)
TARGET = cdma_decoder
DATA = gps_data.txt

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) main.c -o $(TARGET)

run: $(TARGET)
	./$(TARGET) $(DATA)

bench:
	@for opt in 0 1 2 3; do \
		echo "================ -O$$opt ================"; \
		$(CC) -std=c11 -Wall -Wextra -O$$opt main.c -o $(TARGET) && ./$(TARGET) $(DATA); \
	done

clean:
	rm -f $(TARGET)