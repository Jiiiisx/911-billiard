CC      = gcc
CFLAGS  = -std=c99 -Wall -Wextra -O2 -Iinclude
LDFLAGS = -lraylib -lopengl32 -lgdi32 -lwinmm

TARGET  = billiard.exe
SRCS    = src/main.c \
          src/assets.c \
          src/audio_mgr.c \
          src/ui.c \
          src/physics.c \
          src/rules.c \
          src/screens/screen_menu.c \
          src/screens/screen_lobby.c \
          src/screens/screen_settings.c \
          src/screens/screen_leaderboard.c \
          src/screens/screen_arena.c

all: $(TARGET)

$(TARGET): $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $(TARGET) $(LDFLAGS)

run: $(TARGET)
	./$(TARGET)

clean:
	cmd /C "if exist $(TARGET) del /Q $(TARGET)"

.PHONY: all run clean
