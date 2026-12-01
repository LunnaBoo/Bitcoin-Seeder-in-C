CFLAGS   = -Wall -Wextra -pthread -Isrc
LDLIBS   = -lcrypto -lsqlite3 -pthread
TARGET   = dnsseed
RM       = rm -rf

OBJDIR   = build
SRCS     = $(wildcard src/*.c src/*/*.c)
OBJS     = $(patsubst src/%.c,$(OBJDIR)/%.o,$(SRCS))

all: $(TARGET)

$(TARGET): $(OBJS)
	$(CC) $(CFLAGS) -o $@ $(OBJS) $(LDLIBS)

$(OBJDIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	$(RM) $(OBJDIR)

fclean: clean
	$(RM) $(TARGET)

ffclean: fclean
	$(RM) database

re: fclean all

test:
	bash extras/tests/run.sh
