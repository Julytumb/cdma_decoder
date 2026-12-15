CXX = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2
TARGET = cdma_decoder
DATA = gps_data.txt

all: $(TARGET)

$(TARGET): main.cpp
	$(CXX) $(CXXFLAGS) main.cpp -o $(TARGET)

run: $(TARGET)
	./$(TARGET) $(DATA)

clean:
	rm -f $(TARGET)