#ifndef DBERROR_H
#define DBERROR_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PAGE_SIZE 4096
typedef int RC;

#define RC_OK 0
#define RC_FILE_NOT_FOUND 1
#define RC_FILE_HANDLE_NOT_INIT 2
#define RC_WRITE_FAILED 3
#define RC_READ_NON_EXISTING_PAGE 4

#ifndef RC_INVALID_HANDLE
#define RC_INVALID_HANDLE 1001
#endif
#ifndef RC_PINNED_PAGES_IN_BUFFER
#define RC_PINNED_PAGES_IN_BUFFER 1002
#endif
#ifndef RC_BUFFER_POOL_FULL
#define RC_BUFFER_POOL_FULL 1003
#endif
#ifndef RC_RM_NO_MORE_TUPLES
#define RC_RM_NO_MORE_TUPLES 2001
#endif
#ifndef RC_RM_UNKOWN_DATATYPE
#define RC_RM_UNKOWN_DATATYPE 2002
#endif

extern char *RC_message;
void printError (RC error);
char *errorMessage (RC error);

#define THROW(rc, message) do { RC_message = (char *) malloc(strlen(message) + 1); strcpy(RC_message, message); return rc; } while (0)

#define CHECK(code) do { int rc_internal = (code); if (rc_internal != RC_OK) { char *message = errorMessage(rc_internal); printf("ERROR: %s\n", message); free(message); exit(1); } } while (0)
#endif
