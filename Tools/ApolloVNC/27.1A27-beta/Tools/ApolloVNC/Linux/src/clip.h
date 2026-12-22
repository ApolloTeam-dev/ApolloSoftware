
#ifndef CLIP_H
#define CLIP_H

#define MAX_CLIPSIZE 1024*1024*12			// 256 KB

#include <stdint.h>
#include <X11/Xlib.h>

#define CLIP_EMPTY 	0
#define CLIP_NEW 	1
#define CLIP_FROM_VAMPIRE 2
#define CLIP_FROM_LINUX 4

struct ClipText {
	uint32_t	flags;
	uint32_t	size;
	char* 		text;        
};

void InitClip(void);
void FreeClip(void);
void EmptyClip(void);

struct ClipText* GetClipText(Display* dpy);

void CopyText2Clipboard(char *s);
void Replace0CharsBySpace(char *s, uint32_t size);
void SetClipType(uint32_t t);

#endif /* CLIP_H */
