#include<stdio.h>
#include<stdlib.h>
#include<string.h>
#include<unistd.h>
#include<errno.h>
#include<arpa/inet.h>
#include<netinet/in.h>
#include<sys/socket.h>

#define MAX_FRAME_SIZE 65536
#define MAC_ADDRESS_LENGTH 18   /* "xx:xx:xx:xx:xx:xx\0" */


/*---Globals---*/
static struct MACEntry *macTable = NULL;    //pointer to the MAC table
static size_t macTableSize = 0;    //current size of the MAC table
static size_t macTableCapacity = 0;    //current capacity of the MAC table

/*---------MAC Entry Structure---------*/
struct MACEntry
{
    char macAddress[MAC_ADDRESS_LENGTH];
    struct sockaddr_in endpoint;
};

/*---------find MAC entry in MAC table---------*/
static int find_MAC_entry(const char* macAddress)
{
    for(size_t i=0; i<macTableSize; ++i)
    {
        if(strcmp(macTable[i].macAddress, macAddress) == 0)
        {
            return i;    //return the index of the found MAC address
        }
    }
    return -1;    //return -1 if MAC address not found
}


/*---------compare endpoint addresses---------*/
static int compare_endpoint(const struct sockaddr_in *ep1, const struct sockaddr_in *ep2)
{
    return (ep1->sin_family == ep2->sin_family && ep1->sin_port == ep2->sin_port && ep1->sin_addr.s_addr == ep2->sin_addr.s_addr);
}          

/*---------convert IPv4 address to string---------*/
static const char *endpoint_ip(const struct sockaddr_in *endpoint, char *buffer, size_t bufferSize)
{
    if (inet_ntop(AF_INET, &endpoint->sin_addr, buffer, bufferSize) == NULL)
    {
        snprintf(buffer, bufferSize, "unknown");
    }

    return buffer;
}

/*---------update MAC table---------*/
static int update_MAC_table(const char* macAddress, const struct sockaddr_in *endpoint)
{
    int index = find_MAC_entry(macAddress);
    if(index != -1)     //if found
    {
        //update the endpoint address if changed
        if(!compare_endpoint(&macTable[index].endpoint, endpoint))
        {
            macTable[index].endpoint = *endpoint;

            char ip[INET_ADDRSTRLEN];

            printf("[Virtual Switch] Updated MAC entry: %s -> %s:%d\n", macAddress, endpoint_ip(endpoint, ip, sizeof(ip)), ntohs(endpoint->sin_port));
        }
        return 0;  // IMPORTANT: existing MAC entry handled
    }

    //expand the MAC table to insert new entry when not found
    if(macTableSize >= macTableCapacity)
    {
        size_t newCapacity = (macTableCapacity == 0) ? 16 : macTableCapacity * 2;            // set new capacity
        struct MACEntry *newTable = realloc(macTable, newCapacity * sizeof(struct MACEntry));    //reallocate memory for the MAC table
        if(newTable == NULL)
        {
            perror("Failed to expand MAC Table");
            return -1;    //return failure
        }
        macTable = newTable;    //update the MAC table pointer
        macTableCapacity = newCapacity;    //update the capacity
    }

    //insert new entry
    strcpy(macTable[macTableSize].macAddress, macAddress);    //copy the MAC address
    macTable[macTableSize].endpoint = *endpoint;    //copy the endpoint address
    macTableSize++;    //increment the size of the MAC table
    char ip[INET_ADDRSTRLEN];

    printf("[Virtual Switch] Updated MAC entry: %s -> %s:%d\n", macAddress, endpoint_ip(endpoint, ip, sizeof(ip)), ntohs(endpoint->sin_port));
    return 0;    //return success
}


/*---------print MAC table---------*/
static void print_MAC_table()
{
    printf("=================== MAC Forwarding Table ==================\n");
    printf("%-20s %-20s %-10s\n", "MAC Address", "IP Address", "Port");
    printf("-----------------------------------------------------------\n");
    for(size_t i=0; i < macTableSize; i++)
    {
        struct sockaddr_in *ep = &macTable[i].endpoint;
        char ip[INET_ADDRSTRLEN];

        printf("%-20s %-20s %-10d\n", macTable[i].macAddress, endpoint_ip(ep, ip, sizeof(ip)), ntohs(ep->sin_port));
    }
    printf("===========================================================\n");
}

static void bytes_to_mac(const char* bytes, char* macStr)
{
    snprintf(macStr, MAC_ADDRESS_LENGTH, "%02x:%02x:%02x:%02x:%02x:%02x",
             (unsigned char)bytes[0], (unsigned char)bytes[1], (unsigned char)bytes[2],
             (unsigned char)bytes[3], (unsigned char)bytes[4], (unsigned char)bytes[5]);
}


int main()
{
    /*0---------Create UDP Socket---------*/
    int virtualServerSocket = socket(AF_INET, SOCK_DGRAM, 0);
    if(virtualServerSocket < 0)
    {
        perror("Socket creation failed");
        exit(EXIT_FAILURE);
    }

    /*1---------Bind Socket to Address---------*/
    struct sockaddr_in virtualServerAddress = {0};    //struct to hold the address of the virtual server
    virtualServerAddress.sin_family = AF_INET;    //set the address family to IPv4 (type of address to store)
    virtualServerAddress.sin_port = htons(8080);    //set the port number to 8080 
    virtualServerAddress.sin_addr.s_addr = htonl(INADDR_ANY);    //set the IP address to any available address

    if(bind(virtualServerSocket, (struct sockaddr*)&virtualServerAddress, sizeof(virtualServerAddress)) < 0)
    {
        perror("Bind failed");
        exit(EXIT_FAILURE);
    }

    /*2---------Main Loop---------*/
    while(1)
    {
        char readBuffer[MAX_FRAME_SIZE];    //buffer to hold the received data 
        struct sockaddr_in clientAddress;    //struct to hold the address of sender (client)
        socklen_t clientAddressLength = sizeof(clientAddress);

        /*2.1---Read Ethernet Frames from Client---*/
        ssize_t bytesRead = recvfrom(virtualServerSocket, readBuffer, sizeof(readBuffer), 0, (struct sockaddr*)&clientAddress, &clientAddressLength);

        if(bytesRead < 0)
        {
            perror("Receive failed");
            exit(EXIT_FAILURE);
        }

        //minimum check for ethernet frame size, ethernet header is 14 bytes
        if(bytesRead < 14)
        {
            fprintf(stderr, "Received too short frame: %zd bytes, discarded\n", bytesRead);
            continue;
        }

        /*2.2---Parse Ethernet Frame---*/
        char destinationMAC[MAC_ADDRESS_LENGTH], sourceMAC[MAC_ADDRESS_LENGTH];     //store MAC addresses in string format
        bytes_to_mac(readBuffer, destinationMAC);       //convert first 6 bytes of readBuffer to destination MAC address
        bytes_to_mac(readBuffer + 6, sourceMAC);


        //print the frame information
        char clientIP[INET_ADDRSTRLEN];
        printf("----------------------------------------------------------------\n");
        printf("[Virtual Switch] clientAddress<%s:%d>\nSourceMAC<%s>\nDestinationMAC<%s>\nPayloadSize<%zd bytes>",
                  endpoint_ip(&clientAddress, clientIP, sizeof(clientIP)), ntohs(clientAddress.sin_port), sourceMAC, destinationMAC, bytesRead-14);
        printf("----------------------------------------------------------------\n");
        
        /*2.3---Update MAC Address Table---*/
        int index = find_MAC_entry(sourceMAC);    //find the index of the source MAC address in the MAC table
        if(index == -1 || !compare_endpoint(&macTable[index].endpoint, &clientAddress))
        {
            if(update_MAC_table(sourceMAC, &clientAddress) != 0)
            {
                fprintf(stderr, "MAC table update failed for source MAC: %s\n", sourceMAC);
                continue;  //skip forwarding if MAC table update fails
            }
            print_MAC_table();    //print the updated MAC table
        }



        /*2.4---Forward Ethernet Frame---*/
        int sourceIndex = find_MAC_entry(sourceMAC);

        if(sourceIndex == -1)
        {
            fprintf(stderr, "Source MAC not found in MAC table after update: %s\n", sourceMAC);
            continue;  //skip forwarding if source MAC is not found
        }

        if(strcmp(destinationMAC, "ff:ff:ff:ff:ff:ff") == 0)    //check if destination MAC is broadcast
        {
            struct sockaddr_in *broadcastAddress = NULL;    //list to hold unique broadcast addresses
            size_t broadcastCount = 0;    //count of unique broadcast addresses

            for(size_t i=0; i < macTableSize; i++)
            {
                if(strcmp(macTable[i].macAddress, sourceMAC) == 0)    continue;   //skip the source MAC address

                int isUnique = 0;
                for(size_t j=0; j < broadcastCount; j++)
                {
                    if(compare_endpoint(&macTable[i].endpoint, &broadcastAddress[j]))
                    {
                        isUnique = 1;    //found a duplicate, not unique
                        break;
                    }
                }

                if(!isUnique)
                {
                    struct sockaddr_in *temp = realloc(broadcastAddress, (broadcastCount + 1) * sizeof(struct sockaddr_in));
                    if(!temp)       //if memory allocation fails, free previously allocated memory
                    {
                        perror("Failed to allocate memory for broadcast addresses");
                        free(broadcastAddress);
                        break;    //exit the loop on memory allocation failure
                    }

                    broadcastAddress = temp;    //update the broadcast address list
                    broadcastAddress[broadcastCount++] = macTable[i].endpoint;    //add the unique endpoint to the list
                }
            }

            if(broadcastCount > 0)  //if there are unique broadcast addresses, send the frame to each
            {
                printf("=================== Broadcasting Frame ==================\n");
               printf("[Virtual Switch] Broadcasting frame to %zu unique endpoints\n", broadcastCount);
               char endpointIP[INET_ADDRSTRLEN];
               for(size_t i=0; i < broadcastCount; i++)
               {
                    struct sockaddr_in *ep = &broadcastAddress[i];
                    printf("[Virtual Switch] Sending frame to %s:%d\n", endpoint_ip(ep, endpointIP, sizeof(endpointIP)), ntohs(ep->sin_port));

                    sendto(virtualServerSocket, readBuffer, bytesRead, 0, (struct sockaddr*)ep, sizeof(*ep));
                    printf("==================== Frame Sent ==================\n");
               }
            }

            free(broadcastAddress);    //free the allocated memory for broadcast addresses
        }

        else    //if destination MAC is unicast
        {
            int destIndex = find_MAC_entry(destinationMAC);
            if(destIndex != -1)    //if destination MAC is found in the MAC table
            {
                sendto(virtualServerSocket, readBuffer, bytesRead, 0, (struct sockaddr*)&macTable[destIndex].endpoint, sizeof(macTable[destIndex].endpoint));
                printf("[Virtual Switch] Forwarded frame to %s\n", destinationMAC);
            }
            else
            {
                printf("[Virtual Switch] Unknown destination MAC %s. Flooding frame.\n", destinationMAC);

                char endpointIP[INET_ADDRSTRLEN];

                for(size_t i = 0; i < macTableSize; i++)
                {
                    if(compare_endpoint(&macTable[i].endpoint, &clientAddress))
                    {
                        continue;
                    }

                    struct sockaddr_in *ep = &macTable[i].endpoint;

                    printf("[Virtual Switch] Flooding to %s:%d\n", endpoint_ip(ep, endpointIP, sizeof(endpointIP)), ntohs(ep->sin_port));

                    if(sendto(virtualServerSocket, readBuffer, bytesRead, 0, (struct sockaddr *)ep, sizeof(*ep)) < 0)
                    {
                        perror("Unknown unicast forwarding failed");
                    }
                }
            }
        }
    }

    free(macTable);    //free the allocated memory for the MAC table
    close(virtualServerSocket);    //close the socket
    return 0;    //exit the program successfully
}























































