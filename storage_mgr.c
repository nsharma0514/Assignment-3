#include "storage_mgr.h"
#include <stdlib.h>
#include <string.h>

#define HEADER_SIZE sizeof(int)
void initStorageManager (void) { }

static long pageOffset(int pageNum) { return HEADER_SIZE + (long)pageNum * PAGE_SIZE; }

RC createPageFile (char *fileName) {
  FILE *fp = fopen(fileName, "wb+");
  if (!fp) return RC_FILE_NOT_FOUND;
  int total = 1;
  fwrite(&total, sizeof(int), 1, fp);
  char *zero = (char*)calloc(PAGE_SIZE, 1);
  fwrite(zero, 1, PAGE_SIZE, fp);
  free(zero); fclose(fp); return RC_OK;
}

RC openPageFile (char *fileName, SM_FileHandle *fHandle) {
  FILE *fp = fopen(fileName, "rb+");
  if (!fp) return RC_FILE_NOT_FOUND;
  int total = 0; fread(&total, sizeof(int), 1, fp);
  fHandle->fileName = fileName; fHandle->totalNumPages = total; fHandle->curPagePos = 0; fHandle->mgmtInfo = fp;
  return RC_OK;
}

RC closePageFile (SM_FileHandle *fHandle) {
  if (!fHandle || !fHandle->mgmtInfo) return RC_FILE_HANDLE_NOT_INIT;
  fclose((FILE*)fHandle->mgmtInfo); fHandle->mgmtInfo = NULL; return RC_OK;
}

RC destroyPageFile (char *fileName) { return remove(fileName) == 0 ? RC_OK : RC_FILE_NOT_FOUND; }

RC readBlock (int pageNum, SM_FileHandle *fHandle, SM_PageHandle memPage) {
  if (!fHandle || !fHandle->mgmtInfo) return RC_FILE_HANDLE_NOT_INIT;
  if (pageNum < 0 || pageNum >= fHandle->totalNumPages) return RC_READ_NON_EXISTING_PAGE;
  FILE *fp = (FILE*)fHandle->mgmtInfo;
  fseek(fp, pageOffset(pageNum), SEEK_SET);
  size_t r = fread(memPage, 1, PAGE_SIZE, fp);
  if (r != PAGE_SIZE) return RC_READ_NON_EXISTING_PAGE;
  fHandle->curPagePos = pageNum; return RC_OK;
}

int getBlockPos (SM_FileHandle *fHandle) { return fHandle->curPagePos; }

RC readFirstBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { return readBlock(0, fHandle, memPage); }
RC readPreviousBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { int pos = getBlockPos(fHandle); if (pos <= 0) return RC_READ_NON_EXISTING_PAGE; return readBlock(pos - 1, fHandle, memPage); }
RC readCurrentBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { return readBlock(getBlockPos(fHandle), fHandle, memPage); }
RC readNextBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { int pos = getBlockPos(fHandle); if (pos + 1 >= fHandle->totalNumPages) return RC_READ_NON_EXISTING_PAGE; return readBlock(pos + 1, fHandle, memPage); }
RC readLastBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { return readBlock(fHandle->totalNumPages - 1, fHandle, memPage); }

RC writeBlock (int pageNum, SM_FileHandle *fHandle, SM_PageHandle memPage) {
  if (!fHandle || !fHandle->mgmtInfo) return RC_FILE_HANDLE_NOT_INIT;
  if (pageNum < 0 || pageNum >= fHandle->totalNumPages) return RC_READ_NON_EXISTING_PAGE;
  FILE *fp = (FILE*)fHandle->mgmtInfo;
  fseek(fp, pageOffset(pageNum), SEEK_SET);
  size_t w = fwrite(memPage, 1, PAGE_SIZE, fp);
  if (w != PAGE_SIZE) return RC_WRITE_FAILED;
  fflush(fp); fHandle->curPagePos = pageNum; return RC_OK;
}

RC writeCurrentBlock (SM_FileHandle *fHandle, SM_PageHandle memPage) { return writeBlock(getBlockPos(fHandle), fHandle, memPage); }

RC appendEmptyBlock (SM_FileHandle *fHandle) {
  if (!fHandle || !fHandle->mgmtInfo) return RC_FILE_HANDLE_NOT_INIT;
  FILE *fp = (FILE*)fHandle->mgmtInfo;
  char *zero = (char*)calloc(PAGE_SIZE, 1);
  fseek(fp, pageOffset(fHandle->totalNumPages), SEEK_SET);
  size_t w = fwrite(zero, 1, PAGE_SIZE, fp); free(zero);
  if (w != PAGE_SIZE) return RC_WRITE_FAILED;
  fseek(fp, 0, SEEK_SET);
  fHandle->totalNumPages += 1;
  fwrite(&fHandle->totalNumPages, sizeof(int), 1, fp);
  fflush(fp); return RC_OK;
}

RC ensureCapacity (int numberOfPages, SM_FileHandle *fHandle) {
  while (fHandle->totalNumPages < numberOfPages) { RC rc = appendEmptyBlock(fHandle); if (rc != RC_OK) return rc; }
  return RC_OK;
}
