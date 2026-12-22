/* discovery.h - answers the "Scan" of ApolloVNCConnect (see avnc_discovery.h) */
#ifndef DISCOVERY_H
#define DISCOVERY_H

/* start the responder (a child process that ends with the server);
 * rfb_port / vnc_port: the ports the answer names */
void StartDiscovery(unsigned short rfb_port, unsigned short vnc_port, int auth);
int StorePasswd(void);			/* avs storepasswd (install-avnc) */
/* a client is connected (1) or not (0): part of the answer */
void DiscoverySetBusy(int busy);

#endif
