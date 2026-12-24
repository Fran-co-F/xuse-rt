/* red.c - ver red.h */
#ifndef _WIN32
#define _DEFAULT_SOURCE                                          /* sockets y poll con -std=c11 */
#endif
#include "red.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET Sock;
typedef WSAPOLLFD Poll;
#define poll WSAPoll
#define MALO INVALID_SOCKET
#define NADA_TODAVIA() (WSAGetLastError() == WSAEWOULDBLOCK)
#define CERRAR closesocket
#define SIN_SIGPIPE 0
#else
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Sock;
typedef struct pollfd Poll;
#define MALO (-1)
#define NADA_TODAVIA() (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)
#define CERRAR close
#ifdef MSG_NOSIGNAL
#define SIN_SIGPIPE MSG_NOSIGNAL
#else
#define SIN_SIGPIPE 0
#endif
#endif

static char err[200];
static void anotar(const char *que) {
#ifdef _WIN32
    snprintf(err, sizeof err, "%s (error %d)", que, WSAGetLastError());
#else
    snprintf(err, sizeof err, "%s (%s)", que, strerror(errno));
#endif
}
static bool sin_bloquear(Sock s) {
#ifdef _WIN32
    u_long uno = 1; return !ioctlsocket(s, FIONBIO, &uno);
#else
#ifdef SO_NOSIGPIPE
    int uno = 1; setsockopt(s, SOL_SOCKET, SO_NOSIGPIPE, &uno, sizeof uno);
#endif
    fcntl(s, F_SETFD, FD_CLOEXEC); return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) >= 0;
#endif
}
Red red_escuchar(int puerto) {
#ifdef _WIN32
    static bool iniciado; WSADATA w;
    if (!iniciado && WSAStartup(MAKEWORD(2, 2), &w)) { anotar("WSAStartup"); return -1; }
    iniciado = true;
#endif
    Sock s = socket(AF_INET, SOCK_STREAM, 0); int uno = 1; struct sockaddr_in a;
    if (s == MALO) { anotar("socket"); return -1; }
#ifdef _WIN32
    setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&uno, sizeof uno);      /* ahi SO_REUSEADDR deja que dos programas escuchen en el mismo */
#else
    setsockopt(s, SOL_SOCKET, SO_REUSEADDR, &uno, sizeof uno);
#endif
    memset(&a, 0, sizeof a); a.sin_family = AF_INET; a.sin_port = htons((unsigned short)puerto); a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(s, (struct sockaddr *)&a, sizeof a) || listen(s, 8) || !sin_bloquear(s)) { anotar("no se pudo escuchar"); CERRAR(s); return -1; }
    return (Red)s;
}
Red red_aceptar(Red srv) {
    Sock s = accept((Sock)srv, NULL, NULL); if (s == MALO) return -1;
    if (!sin_bloquear(s)) { CERRAR(s); return -1; }
    return (Red)s;
}
long red_recibir(Red s, void *b, size_t n) { long r = (long)recv((Sock)s, b, n > 1 << 20 ? 1 << 20 : (int)n, 0); return r < 0 && NADA_TODAVIA() ? -2 : r < 0 ? -1 : r; }
long red_enviar(Red s, const void *b, size_t n) { long r = (long)send((Sock)s, b, n > 1 << 20 ? 1 << 20 : (int)n, SIN_SIGPIPE); return r < 0 && NADA_TODAVIA() ? 0 : r < 0 ? -1 : r; }
void red_esperar(const Red *s, const bool *escribir, int n, int ms) {
    Poll p[32]; if (n > 32) n = 32;
    for (int i = 0; i < n; i++) { p[i].fd = (Sock)s[i]; p[i].events = (short)(POLLIN | (escribir[i] ? POLLOUT : 0)); p[i].revents = 0; }
    (void)poll(p, (unsigned)n, ms);
}
void red_cerrar(Red s) { if (s >= 0) CERRAR((Sock)s); }
/* closesocket de Windows deja la conexion abierta mientras quede algo por entregar: con el que no lee nunca, para siempre */
void red_cortar(Red s) {
    struct linger l = { 1, 0 }; if (s < 0) return;
    setsockopt((Sock)s, SOL_SOCKET, SO_LINGER, (const char *)&l, sizeof l); CERRAR((Sock)s);
}
const char *red_error(void) { return err; }
