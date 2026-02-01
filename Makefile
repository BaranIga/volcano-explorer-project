CXX := g++
CXXFLAGS := -std=c++17 -I./include -I./src -Wall -O2

# Biblioteki dla Windows (MSYS2)
LIBS := -lglfw3 -lopengl32 -lgdi32

TARGET := wulkan

# Wszystkie pliki źródłowe, w tym glad.c
SRC := src/glad.c src/main.cpp 

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET) $(LIBS)

run: $(TARGET)
	./$(TARGET)

clean:
	rm -f $(TARGET)
