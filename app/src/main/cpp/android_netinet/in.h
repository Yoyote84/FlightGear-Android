#ifndef NETINET_IN_H
#define NETINET_IN_H 1

/* Android NDK sysroot does not ship netinet/in.h. Provide the minimal
   declarations required by JSBSim's FGfdmSocket (network I/O, unused by the
   EGL Test A prototype). */
#include <sys/socket.h>
#include <stdint.h>

struct in_addr {
    uint32_t s_addr;
};

struct sockaddr_in {
    sa_family_t sin_family;
    uint16_t    sin_port;
    struct in_addr sin_addr;
    unsigned char sin_zero[8];
};

#ifndef AF_INET
#define AF_INET 2
#endif
#ifndef SOCK_STREAM
#define SOCK_STREAM 1
#endif
#ifndef SOCK_DGRAM
#define SOCK_DGRAM 2
#endif
#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif
#ifndef IPPROTO_UDP
#define IPPROTO_UDP 17
#endif
#ifndef INADDR_ANY
#define INADDR_ANY 0
#endif

#endif /* NETINET_IN_H */
