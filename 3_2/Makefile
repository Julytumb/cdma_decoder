CXX = g++
OPT ?= 2
CXXFLAGS = -std=c++17 -Wall -Wextra -O$(OPT)
TARGET = cdma_decoder
DATA = gps_data.txt

all: $(TARGET)

$(TARGET): main.cpp
	$(CXX) $(CXXFLAGS) main.cpp -o $(TARGET)

run: $(TARGET)
	./$(TARGET) $(DATA)

bench:
	@for opt in 0 1 2 3; do \
		echo "================ -O$$opt ================"; \
		$(CXX) -std=c++17 -Wall -Wextra -O$$opt main.cpp -o $(TARGET) && ./$(TARGET) $(DATA); \
	done

clean:
	rm -f $(TARGET)