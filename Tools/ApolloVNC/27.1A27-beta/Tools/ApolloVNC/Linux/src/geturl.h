#ifndef GETURL_H
#define GETURL_H

#include <stddef.h>
#include <X11/Xlib.h>

/* "Get" (ApolloVNCClient): copy the url of the browser into url (len bytes).
 * after_click != 0: the request comes from the fullscreen corner, whose click
 * also reached Linux (Esc first to close what it may have opened).
 * Returns 1 if a fresh url was copied, 0 otherwise (with a message). */
int FetchBrowserURL(Display *d, int after_click, char *url, size_t len);

#endif /* GETURL_H */
