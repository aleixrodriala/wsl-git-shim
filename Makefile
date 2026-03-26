CC = x86_64-w64-mingw32-gcc
CFLAGS = -O2 -Wall -Wextra
TARGET = git.exe

all: $(TARGET)

$(TARGET): main.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f $(TARGET)
