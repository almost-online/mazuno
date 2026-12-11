PBSDK ?= /home/squale/developpement/PBSDK
CXX = $(PBSDK)/bin/arm-linux-g++
CXXFLAGS = -O2 -Wall -Wextra
LDFLAGS = -linkview

all: mazuno.app

mazuno.app: mazuno.cpp
	$(CXX) $(CXXFLAGS) mazuno.cpp -o $@ $(LDFLAGS)

clean:
	rm -f mazuno.app

.PHONY: all clean