#ifndef NET_H
#define NET_H

#ifdef TARGET32

#include <stddef.h>

int  net_init(void);
void net_shutdown(void);

/* Returns socket fd >= 0 on success, -1 on error. */
int  net_connect(const char *host, unsigned short port);
void net_close(int sock);

/* mbedTLS bio callbacks: ctx is (int *) pointing to socket fd. */
int  net_send(void *ctx, const unsigned char *buf, size_t len);
int  net_recv(void *ctx, unsigned char *buf, size_t len);

#endif /* TARGET32 */
#endif /* NET_H */
