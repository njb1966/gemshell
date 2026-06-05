#ifdef TARGET32

#include <stdio.h>
#include <string.h>
#include <io.h>          /* dup, dup2, open, close */
#include <fcntl.h>       /* O_WRONLY, O_BINARY */

/* Watt-32 BSD socket API */
#include <tcp.h>
#include <sys/socket.h>
#include <netdb.h>
#include <netinet/in.h>

/* mbedTLS net error codes (header-only; MBEDTLS_NET_C not compiled) */
#include "mbedtls/net_sockets.h"

#include "net.h"

#define NET_TIMEOUT_SEC 8   /* seconds before giving up on any network op */

static int gs_watt_ready = 0;

int net_init(void)
{
    int saved_out, saved_err, nul_fd, ret;

    if (gs_watt_ready) return 0;
    _watt_do_exit = 0;

    /* Redirect DOS handles 1/2 to NUL to suppress Watt-32 startup messages.
       Watt-32 writes directly via INT 21h/AH=40h so we must redirect at the
       handle level, not just the C stdio FILE* level. */
    saved_out = dup(1);
    saved_err = dup(2);
    nul_fd = open("NUL", O_WRONLY | O_BINARY);
    if (nul_fd < 0) nul_fd = open("nul", O_WRONLY | O_BINARY);
    if (nul_fd >= 0) {
        dup2(nul_fd, 1);
        dup2(nul_fd, 2);
        close(nul_fd);
    }

    ret = sock_init();

    if (saved_out >= 0) { dup2(saved_out, 1); close(saved_out); }
    if (saved_err >= 0) { dup2(saved_err, 2); close(saved_err); }

    if (ret != 0) return -1;

    /* Apply timeouts so blocking calls never hang indefinitely.
       sock_delay controls BSD connect() via tcp_LONGTIMEOUT (1000*sock_delay ms).
       dns_timeout and sock_data_timeout are in seconds. */
    dns_timeout       = NET_TIMEOUT_SEC;   /* DNS lookup (seconds) */
    sock_delay        = NET_TIMEOUT_SEC;   /* BSD connect() (seconds) */
    sock_data_timeout = NET_TIMEOUT_SEC;   /* recv() data wait (seconds) */

    gs_watt_ready = 1;
    return 0;
}

void net_shutdown(void)
{
    gs_watt_ready = 0;
}

int net_connect(const char *host, unsigned short port)
{
    struct hostent    *he;
    struct sockaddr_in addr;
    int                sock;

    he = gethostbyname(host);
    if (!he) return -1;

    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_port   = htons(port);
    memcpy(&addr.sin_addr, he->h_addr_list[0], (size_t)he->h_length);

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) return -1;

    /* Blocking connect — sock_delay (set above) limits it to NET_TIMEOUT_SEC */
    if (connect(sock, (struct sockaddr *)&addr, sizeof(addr)) != 0) {
        closesocket(sock);
        return -1;
    }

    return sock;
}

void net_close(int sock)
{
    closesocket(sock);
}

/* ctx is (int *) pointing to the socket fd */
int net_send(void *ctx, const unsigned char *buf, size_t len)
{
    int fd  = *(int *)ctx;
    int ret = send(fd, (const char *)buf, (int)len, 0);
    if (ret < 0) return MBEDTLS_ERR_NET_SEND_FAILED;
    return ret;
}

int net_recv(void *ctx, unsigned char *buf, size_t len)
{
    int fd  = *(int *)ctx;
    int ret = recv(fd, (char *)buf, (int)len, 0);
    if (ret < 0) return MBEDTLS_ERR_NET_RECV_FAILED;
    if (ret == 0) return MBEDTLS_ERR_NET_CONN_RESET;
    return ret;
}

#endif /* TARGET32 */
