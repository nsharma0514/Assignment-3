CC = gcc
CFLAGS = -std=c11 -Wall -Wextra -O2

OBJS = dberror.o storage_mgr.o buffer_mgr.o buffer_mgr_stat.o expr.o rm_serializer.o record_mgr.o

all: test_assign3_1 test_expr

test_assign3_1: $(OBJS) test_assign3_1.o
	$(CC) $(CFLAGS) -o $@ $^

test_expr: $(OBJS) test_expr.o
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c $<

clean:
	rm -f *.o test_assign3_1 test_expr table_r.tbl
