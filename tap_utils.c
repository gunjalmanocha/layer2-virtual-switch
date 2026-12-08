#include "tap_utils.h"
#include <errno.h>

int tap_alloc(char* device)
{
    struct ifreq ifr;
    int fd;

    if((fd = open("/dev/net/tun", O_RDWR)) < 0)
    {
        return fd;
    }

    memset(&ifr, 0, sizeof(ifr));

    ifr.ifr_flags = IFF_TAP | IFF_NO_PI;

    if(*device)
    {
        strncpy(ifr.ifr_name, device, IFNAMSIZ - 1);
    }

    if(ioctl(fd, TUNSETIFF, (void*)&ifr) < 0)
    {
        int saved_errno = errno;
        close(fd);
        errno = saved_errno;
        return -1;
    }

    strcpy(device, ifr.ifr_name);

    return fd;
}