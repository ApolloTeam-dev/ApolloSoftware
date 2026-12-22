/* vncdes.h - the DES of the VNC authentication (see vncdes.c) */
#ifndef VNCDES_H
#define VNCDES_H

#define VNCDES_CHALLENGE	16

void VncDesResponse(unsigned char *challenge, const char *password);
void VncDesDecryptPasswd(const unsigned char *enc, char *pw);
void VncDesEncryptPasswd(const char *pw, unsigned char *enc);	/* enc: 8 bytes */

#endif
