#ifndef ANDROID_SOCKET_STUB_H
#define ANDROID_SOCKET_STUB_H

/* Android NDK does not ship netinet/in.h in the sysroot. Provide the minimal
   sockaddr_in stub required by JSBSim's FGfdmSocket (network I/O, unused by
   the EGL Test A prototype). */
#include <sys/socket.h>
#include <stdint.h>

#ifndef sockaddr_in_defined
#define sockaddr_in_defined 1
struct in_addr {
    uint32_t s_addr;
};
struct sockaddr_in {
    sa_family_t sin_family;   // short
    uint16_t      sin_port;
    struct in_addr sin_addr;
    unsigned char sin_zero[8];
};
#endif

#endif // ANDROID_SOCKET_STUB_H
