
// gcc -Wall -Wextra -o clipboardtext clipboardtext.c -lX11

#include "clip.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ClipText GlobalClip;
char* clip_utf8;			// clipboard text converted to utf-8 (2 bytes per latin-1 char max)

extern uint16_t OPTION_verbose;

void InitClip(void)
{
	GlobalClip.flags = CLIP_EMPTY;
   	GlobalClip.size = 0;
	GlobalClip.text = malloc(MAX_CLIPSIZE);  
	clip_utf8 = malloc(2 * (MAX_CLIPSIZE) + 1);	
	if ((!GlobalClip.text) || (!clip_utf8))
	{
		printf("Memory allocation error for clipboard\n");
 	}
}

void FreeClip(void)
{
    if (GlobalClip.text) free(GlobalClip.text);  
	if (clip_utf8) free(clip_utf8); 
}

void EmptyClip(void)
{
     GlobalClip.flags = CLIP_EMPTY; 
}

/* convert clipboard text from the Vampire (latin-1) to utf-8 for X11
 * => keep tab and return, drop the other control characters
 * => d must have room for 2*strlen(s)+1 bytes
 * returns the length of d
 */
size_t ClipLatin1ToUTF8(const char* src, char* d)
{
	const unsigned char *s = (const unsigned char*)src;
	char *start = d;

	for (; *s; s++)
	{
		if (*s >= 128)
		{
			// latin-1 to utf-8 conversion
			*d++ = 0xc2 + (*s > 0xbf);
			*d++ = (*s & 0x3f) + 0x80;
		}
		else if ((*s >= ' ') || (*s == '\n') || (*s == '\t'))
		{
			*d++ = *s;
		}
	}
	*d = 0;
	return d - start;
}

void Replace0CharsBySpace(char* s, uint32_t n)
{
	if (n>2)
	{	
		n -= 2;	
		while (n--)
		{
			//printf("%u = %c\n", n, *s);
			if (*s == 0) { /*printf("0 => space\n");*/ *s = ' '; }
			s++;
		}
	}
}

void CopyText2Clipboard(char *s)
{
	// copy s to both clipboard and GlobalClip.text
	strncpy(GlobalClip.text, s, MAX_CLIPSIZE - 1);
	GlobalClip.text[MAX_CLIPSIZE - 1] = 0;
	{
		/* the text goes to xclip's stdin, never into a command line:
		 * clipboard contents can't be executed by the shell */
		FILE *p;
		size_t len;

		if (!clip_utf8) return;
		len = ClipLatin1ToUTF8(GlobalClip.text, clip_utf8);
		if ((p = popen("xclip -selection clipboard", "w")))
		{
			fwrite(clip_utf8, 1, len, p);
			pclose(p);
		}
		else perror("popen(xclip) failed");
	}
}

void SetClipType(uint32_t t)
{
	// clear old type
	GlobalClip.flags &= ~CLIP_FROM_VAMPIRE;
	GlobalClip.flags &= ~CLIP_FROM_LINUX;
	// set new type
	GlobalClip.flags |= t;
}


int GetUtf8CharacterLength( unsigned char utf8Char )
{
    if ( utf8Char < 0x80 ) return 1;
    else if ( ( utf8Char & 0x20 ) == 0 ) return 2;
    else if ( ( utf8Char & 0x10 ) == 0 ) return 3;
    else if ( ( utf8Char & 0x08 ) == 0 ) return 4;
    else if ( ( utf8Char & 0x04 ) == 0 ) return 5;

    return 6;
}

char Utf8ToLatin1Character( char *s, int *readIndex )
{
	unsigned int v;
    int len = GetUtf8CharacterLength( /*static_cast<unsigned char>*/ (unsigned char)( s[ *readIndex ] ) );
    if ( len == 1 )
    {
        char c = s[ *readIndex ];
        (*readIndex)++;

        return c;
    }

    v = ( s[ *readIndex ] & ( 0xff >> ( len + 1 ) ) ) << ( ( len - 1 ) * 6 );
    (*readIndex)++;
    for ( len-- ; len > 0 ; len-- )
    {
        v |= ( /*static_cast<unsigned char>*/ (unsigned char)( s[ *readIndex ] ) - 0x80 ) << ( ( len - 1 ) * 6 );
        (*readIndex)++;
    }

    return (char)( v > 0xff ) ? (char)0 : (char)v;
}

// overwrites s in place
char *Utf8ToLatin1String( char *s )
{
	int readIndex, writeIndex;
	char c;
    for (readIndex = 0, writeIndex = 0 ; ; writeIndex++ )
    {
        if ( s[ readIndex ] == 0 )
        {
            s[ writeIndex ] = 0;
            break;
        }

        c = Utf8ToLatin1Character( s, &readIndex );
        if ( c == 0 )
        {
            c = '_';
        }

        s[ writeIndex ] = c;
    }

    return s;
}

struct ClipText* get_txt_prop(Display *dpy, Window w, Atom p)
{
    Atom da, incr, type;
    int di;
    unsigned long size, dul;
    unsigned char *prop_ret = NULL;

    /* Dummy call to get type and size. */
    XGetWindowProperty(dpy, w, p, 0, 0, False, AnyPropertyType,
                       &type, &di, &dul, &size, &prop_ret);
    XFree(prop_ret);

    incr = XInternAtom(dpy, "INCR", False);
    if (type == incr)
    {
        printf("Data too large and INCR mechanism not implemented\n");
        return NULL;
    }

    /* Read the data in one go. */
//    printf("Property size: %lu\n", size); // size contains the number of chars
	
    XGetWindowProperty(dpy, w, p, 0, size, False, AnyPropertyType,
                       &da, &di, &dul, &dul, &prop_ret);
    // printf("%s", prop_ret);		// prop_ret contains the text (char*)
    // fflush(stdout);
	Utf8ToLatin1String((char*)prop_ret);
	size = strlen((char*)prop_ret);
	if (size >= MAX_CLIPSIZE) size = MAX_CLIPSIZE - 1;

	if (size)    
	{
		//printf("We have clipboard data: size: %u GlobalClip.size: %u\n", size, GlobalClip.size);
		// we have clipboard data
		//if (!strncmp(prop_ret, GlobalClip.text, size))
		if (size+1 != GlobalClip.size)		
		{
//			printf("New data1: size: %u GlobalClip.size: %u\n", size, GlobalClip.size);
			//printf("prop_ret: %s\n", prop_ret);
			// clipboard is different from old one => copy it (=> send it later)
			strncpy(GlobalClip.text, (char*)prop_ret, size+1);
			GlobalClip.size = size+1;
			//printf("COPY: GlobalClip.text: %s\n", GlobalClip.text);
			// do not copy modified Amiga clipboard back to Amiga!
			if (!(GlobalClip.flags & CLIP_FROM_VAMPIRE)) GlobalClip.flags = CLIP_NEW;
		} 
		else if (strcmp(GlobalClip.text, (char*)prop_ret))
		{
			// same size, but text is different 
			/*printf("same size (%u) => compare strings\n", size);
			printf("GloablClip.text (%u): >%s<\n", strlen(GlobalClip.text), GlobalClip.text);
			printf("New text (%u): >%s<\n", strlen(prop_ret), prop_ret);
		    printf("=> strings are different\n=>create a new clip!");
			*/

			strncpy(GlobalClip.text, (char*)prop_ret, size+1);
			GlobalClip.size = size+1;  			
			GlobalClip.flags = CLIP_NEW;
		}
		else GlobalClip.flags = CLIP_EMPTY; // same size, same content => clip has not changed
	} //else GlobalClip.size = 0;	// 0 <=> "no new clipboard data"

	XFree(prop_ret);

    /* Signal the selection owner that we have successfully read the
     * data. */
    XDeleteProperty(dpy, w, p);
	
	if (GlobalClip.flags & CLIP_FROM_VAMPIRE)
	{
		GlobalClip.flags = 0;
		return NULL;
	}	
	if (GlobalClip.flags == CLIP_NEW) return &GlobalClip;
	else return NULL;
}

struct ClipText* GetClipText(Display* dpy)
{
    //Display *dpy;
    Window owner, target_window, root;
    int screen;
    Atom sel, target_property, utf8;
    XEvent ev;
    XSelectionEvent *sev;
	struct ClipText *ct;
	
/*    dpy = XOpenDisplay(NULL);
    if (!dpy)
    {
        fprintf(stderr, "Could not open X display\n");
        return 1;
    }
*/
    screen = DefaultScreen(dpy);
    root = RootWindow(dpy, screen);

retry:
    sel = XInternAtom(dpy, "CLIPBOARD", False);
    utf8 = XInternAtom(dpy, "UTF8_STRING", False);

    owner = XGetSelectionOwner(dpy, sel);
    if (owner == None)
    {
        printf("'CLIPBOARD' has no owner => set a dummy clipboard\n");
		system("echo 'dummy' | xclip -selection clipboard");
		goto retry; 
        //return 1;
    }
    //printf("0x%lX\n", owner);

    /* The selection owner will store the data in a property on this
     * window: */
    target_window = XCreateSimpleWindow(dpy, root, -10, -10, 1, 1, 0, 0, 0);

    /* That's the property used by the owner. Note that it's completely
     * arbitrary. */
    target_property = XInternAtom(dpy, "PENGUIN", False);

    /* Request conversion to UTF-8. Not all owners will be able to
     * fulfill that request. */
    XConvertSelection(dpy, sel, utf8, target_property, target_window,
                      CurrentTime);

    for (;;)
    {
        XNextEvent(dpy, &ev);
        switch (ev.type)
        {
            case SelectionNotify:
                sev = (XSelectionEvent*)&ev.xselection;
                if (sev->property == None)
                {
                	// this error happens when the user copies anything but text
                	// (e.g. graphical content) to the clipboard
                	// => in order to avoid to many error messages,
                	// only print this with verbose=1
                	// (This is not a critical error - more a "warning").
                    if (OPTION_verbose==1) printf("Conversion could not be performed.\n");
                   XDestroyWindow(dpy, target_window);
                    return NULL;
                }
                else
                {
//					printf("Conversion done - show text:\n");
                    ct = get_txt_prop(dpy, target_window, target_property);
					//printf("ct: %p\n", ct); 
					XDestroyWindow(dpy, target_window);
					if (ct) return ct;	
					else return NULL;	
                }
                break;
        }
    }
}
