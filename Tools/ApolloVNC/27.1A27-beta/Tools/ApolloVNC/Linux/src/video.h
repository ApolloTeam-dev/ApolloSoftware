#ifndef VIDEO_H
#define VIDEO_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_DOWNLOAD_SITES 100
#define MAX_ARGUMENTS 3

extern char *urllist[MAX_DOWNLOAD_SITES];
extern char *list2d[MAX_DOWNLOAD_SITES][MAX_ARGUMENTS];
 
void LoadVideoDescriptors(char *s);
int URLInList(char* url);
void FreeVideoDescriptors(void);

#endif /* VIDEO_H */
