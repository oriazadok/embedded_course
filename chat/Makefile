CC      = gcc
CFLAGS  = -Wall -Wextra -g
LDLIBS  = -lreadline
TARGETS = chat_server chat_client

all: $(TARGETS)

$(TARGETS): %: %.o
	$(CC) $(CFLAGS) -o $@ $^ $(LDLIBS)

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f $(TARGETS) *.o

.PHONY: all clean