#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include "tap_utils.h"
#include "sys_utils.h"
#include <stdbool.h>
#include <assert.h>
#include <stdint.h>
#include <arpa/inet.h>
#include <net/ethernet.h>
#include <pthread.h>

struct virtualPortContext
{
    int tap_fd;
    int virtualPortSocket;    //UDP socket to communicate with the virtual switch
    struct sockaddr_in virtualSwitchAddress;   //struct to hold the address of the virtual switch server
};

void virtualPort_init(struct virtualPortContext *vportCtx, const char *server_IP, int server_Port, const char *tap_name);

void *forward_ether_data_to_switch(void *portCtx);

void *forward_ether_data_to_tap(void *portCtx);

int main(int argc, char *argv[])
{
    if(argc != 4)
    {
        ERROR_PRINT_THEN_EXIT("usage: virtualPort {server_IP} {server_Port} {tap_name}\n");
    }

    const char *server_IP = argv[1];
    const char *tap_name = argv[3];

    /* Validate port */
    char *endptr;
    long port = strtol(argv[2], &endptr, 10);

    if (*argv[2] == '\0' || *endptr != '\0' || port < 1 || port > 65535)
    {
        ERROR_PRINT_THEN_EXIT("Invalid server port\n");
    }

    int server_Port = (int)port;

    struct virtualPortContext vportCtx;     //contains the context for the virtual port, including the TAP device and socket information
 
    virtualPort_init(&vportCtx, server_IP, server_Port, tap_name);    //initialize the virtual port context with server IP and port

    /*------------create a thread to forward data from the virtual port to the virtual switch------------*/
    pthread_t UPforwardThread;
    if(pthread_create(&UPforwardThread, NULL, forward_ether_data_to_switch, &vportCtx) != 0)
    {
        ERROR_PRINT_THEN_EXIT("Failed to create UP forward Thread %s\n", strerror(errno));
    }

    /*------------create a thread to forward data from the virtual switch to the virtual port------------*/
    pthread_t DOWNforwardThread;
    if(pthread_create(&DOWNforwardThread, NULL, forward_ether_data_to_tap, &vportCtx) != 0)
    {
        ERROR_PRINT_THEN_EXIT("Failed to create DOWN forward Thread %s\n", strerror(errno));
    }

    /*------------wait for the threads to finish------------*/
    if(pthread_join(UPforwardThread, NULL) != 0 || pthread_join(DOWNforwardThread, NULL) != 0)
    {
        ERROR_PRINT_THEN_EXIT("Failed to join threads %s\n", strerror(errno));
    }
    
    return 0;
}

/*---------initialize the virtual port context---------*/
void virtualPort_init(struct virtualPortContext *vportCtx, const char *server_IP, int server_Port,const char *tap_name)
{
    //initialize the TAP device
    char interfaceName[IFNAMSIZ];
    if (strlen(tap_name) >= IFNAMSIZ)
    {
        ERROR_PRINT_THEN_EXIT("TAP interface name is too long\n");
    }
    snprintf(interfaceName, sizeof(interfaceName), "%s", tap_name);
    int tap_fd = tap_alloc(interfaceName);

    if(tap_fd < 0)
    {
        ERROR_PRINT_THEN_EXIT("Failed to allocate TAP device %s\n", strerror(errno));
    }

    //create a UDP socket for the virtual port
    int virtualPortSocket = socket(AF_INET, SOCK_DGRAM, 0);    
    if(virtualPortSocket < 0)
    {
        ERROR_PRINT_THEN_EXIT("Failed to create UDP socket %s\n", strerror(errno));
    }

    //initialize the virtual switch address
    struct sockaddr_in virtualSwitchAddress;
    memset(&virtualSwitchAddress, 0, sizeof(virtualSwitchAddress));
    virtualSwitchAddress.sin_family = AF_INET;    //set the address family to IPv4
    virtualSwitchAddress.sin_port = htons(server_Port);    //set the port number
    if(inet_pton(AF_INET, server_IP, &virtualSwitchAddress.sin_addr) != 1)
    {
        ERROR_PRINT_THEN_EXIT("Invalid server IP address %s\n", strerror(errno));
    }

    //store the initialized values in the virtual port context
    vportCtx->tap_fd = tap_fd;
    vportCtx->virtualPortSocket = virtualPortSocket;
    vportCtx->virtualSwitchAddress = virtualSwitchAddress;

    printf("[Virtual Port] Initialized with TAP device %s, UDP socket %d, connected to virtual switch at %s:%d\n", 
           interfaceName, virtualPortSocket, server_IP, server_Port);
}

/*---------forward Ethernet data from the virtual port (TAP) to the virtual switch---------*/
void *forward_ether_data_to_switch(void *portCtx)
{
    struct virtualPortContext *vportCtx = (struct virtualPortContext *)portCtx;
    char ethernetFrame[ETH_FRAME_LEN];    //byte buffer to hold the Ethernet frame
    while(true)
    {
        //read data from the TAP device
        ssize_t bytesRead = read(vportCtx->tap_fd, ethernetFrame, sizeof(ethernetFrame));
        if(bytesRead > 0)
        {
            if(bytesRead < 14)
            {
                fprintf(stderr, "Invalid Ethernet frame received: %zd bytes\n", bytesRead);
                continue;
            }    //ensure the Ethernet frame has at least the header size

            const struct ether_header *ethHeader = (const struct ether_header *)ethernetFrame; //cast the read buffer to an Ethernet header structure

            //send the Ethernet frame to the virtual switch
            ssize_t bytesSent = sendto(vportCtx->virtualPortSocket, ethernetFrame, bytesRead, 0, 
                                    (struct sockaddr *)&vportCtx->virtualSwitchAddress, sizeof(vportCtx->virtualSwitchAddress));

            if(bytesSent != bytesRead)
            {
                fprintf(stderr, "sendto size mismatch: ether_datasz=%zd, sendsz=%zd\n", bytesRead, bytesSent);
            }                        

            printf("[Virtual Port] Sent to VSwitch:"
             " Destination MAC<%02x:%02x:%02x:%02x:%02x:%02x>"
             " Source MAC<%02x:%02x:%02x:%02x:%02x:%02x>"
             " Ether Type<%04x>"
             " Bytes Read=<%zd>\n",
             ethHeader->ether_dhost[0], ethHeader->ether_dhost[1], ethHeader->ether_dhost[2], ethHeader->ether_dhost[3], ethHeader->ether_dhost[4], ethHeader->ether_dhost[5],
             ethHeader->ether_shost[0], ethHeader->ether_shost[1], ethHeader->ether_shost[2], ethHeader->ether_shost[3], ethHeader->ether_shost[4], ethHeader->ether_shost[5],
             ntohs(ethHeader->ether_type),
             bytesRead);

        }
    }
}

/*---------forward Ethernet data from the virtual switch to the virtual port (TAP)---------*/
void *forward_ether_data_to_tap(void *portCtx)
{
    char ethernetFrame[ETH_FRAME_LEN];    //byte buffer to hold the Ethernet frame
    struct virtualPortContext *vportCtx = (struct virtualPortContext *)portCtx;
    while(true)
    {
        //receive data from the virtual switch
        struct sockaddr_in senderAddress;
        socklen_t addrLen = sizeof(senderAddress);

        ssize_t bytesReceived = recvfrom(vportCtx->virtualPortSocket, ethernetFrame, sizeof(ethernetFrame), 0, (struct sockaddr *)&senderAddress,&addrLen);

        if(bytesReceived > 0)
        {
            if(bytesReceived < 14)
            {
                fprintf(stderr, "Invalid Ethernet frame received: %zd bytes\n", bytesReceived);
                continue;
            }    //ensure the Ethernet frame has at least the header size

            const struct ether_header *ethHeader = (const struct ether_header *)ethernetFrame; //cast the received buffer to an Ethernet header structure

            // Write the Ethernet frame to the TAP device
            ssize_t bytesWritten = write(vportCtx->tap_fd, ethernetFrame, bytesReceived);

            if (bytesWritten < 0)
            {
                perror("[Virtual Port] TAP write failed");
            }
            else if (bytesWritten != bytesReceived)
            {
                fprintf(stderr,
                    "[Virtual Port] Partial TAP write: %zd / %zd bytes\n",
                    bytesWritten, bytesReceived);
            }
            else
            {
                printf("[Virtual Port] Successfully injected %zd bytes into TAP\n",
                       bytesWritten);
            }
    

            printf("[Virtual Port] Received from VSwitch:"
             " Destination MAC<%02x:%02x:%02x:%02x:%02x:%02x>"
             " Source MAC<%02x:%02x:%02x:%02x:%02x:%02x>"
             " Ether Type<%04x>"
             " Bytes Received=<%zd>\n",
             ethHeader->ether_dhost[0], ethHeader->ether_dhost[1], ethHeader->ether_dhost[2], ethHeader->ether_dhost[3], ethHeader->ether_dhost[4], ethHeader->ether_dhost[5],
             ethHeader->ether_shost[0], ethHeader->ether_shost[1], ethHeader->ether_shost[2], ethHeader->ether_shost[3], ethHeader->ether_shost[4], ethHeader->ether_shost[5],
             ntohs(ethHeader->ether_type),
             bytesReceived);
       
    }
    }
}
