CXXFLAGS = -std=c++17 -O2 -Wall -Wextra
all: spp spp.exe
spp: linux.cpp timer.hpp steam.hpp cores.hpp
	g++ $(CXXFLAGS) linux.cpp -o $@ $$(pkg-config --cflags --libs gtk+-3.0)
spp.exe: windows.cpp timer.hpp steam.hpp cores.hpp
	x86_64-w64-mingw32-g++ $(CXXFLAGS) -municode -mwindows -static windows.cpp -o $@ -lcomdlg32 -lshell32 -lgdi32 -s
test: test.cpp timer.hpp steam.hpp cores.hpp
	g++ $(CXXFLAGS) test.cpp -o $@
	./test
.PHONY: all test release
release: all test
	python3 performance-lab/package.py
	zip -j Linux-x64.zip spp README.md Stellaris-Performance-Lab.zip
	zip -j Windows-x64.zip spp.exe README.md Stellaris-Performance-Lab.zip
