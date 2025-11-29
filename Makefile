CC=gcc
CFLAGS=-std=c99 -Werror -Wall -Wextra -Wvla -pedantic
SRCS=src/main.c src/config/config.c src/daemon/daemon.c src/http/request.c src/http/response.c src/server/core_server.c src/utils/file/file.c src/utils/mime/mime.c src/utils/buffer/buffer.c src/utils/date/get_date.c src/utils/string/string.c src/logger/logger.c
OBJS=$(SRCS:.c=.o)



httpd: $(SRCS)
	$(CC) $(CFLAGS) -o httpd $(SRCS)


check: 
	pytest tests/

clean: 
	$(RM) out.log httpd $(OBJS)

debug: CFLAGS +=  -g -fsanitize=address
debug: LDFLAGS += -fsanitize=address
debug: httpd
