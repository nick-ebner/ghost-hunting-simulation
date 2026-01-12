CC = gcc
CFLAGS = -Wall -pthread
TARGET = final
SRCS = main.c \
       house.c \
       hunter.c \
       ghost.c \
       helpers.c
OBJS = $(SRCS:.c=.o)
all: $(TARGET)	
$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) $(OBJS) -o $(TARGET)

%.o: %.c defs.h helpers.h
	$(CC) $(CFLAGS) -c $< -o $@
clean:
	rm -f $(OBJS) $(TARGET) 
