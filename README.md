# Layer 2 Virtual Switch in C

A simplified Layer 2 virtual switch implemented in C using Linux TAP interfaces and UDP sockets. The project enables communication between isolated virtual hosts by forwarding Ethernet frames through a central virtual switch.

## Overview

This project demonstrates the fundamentals of Ethernet frame forwarding and virtual networking through a userspace virtual switch.

The implementation consists of:
- **Virtual Switch:** Receives Ethernet frames over UDP, learns source MAC addresses, and forwards frames based on destination MAC addresses.
- **Virtual Ports:** Connect Linux TAP interfaces to the virtual switch using UDP sockets.
- **MAC Learning:** Maintains a MAC address table to associate MAC addresses with their corresponding virtual endpoints.
- **Frame Forwarding:** Supports unicast forwarding for known destinations and flooding for unknown destinations.

## Architecture

```text
             Host 1
        10.1.1.101
             |
        TAP Interface
          tapyuan
             |
       Virtual Port 1
             |
          UDP Socket
             |
      +----------------+
      |  Virtual Switch|
      |   UDP : 8080   |
      |                |
      |   MAC Table    |
      +----------------+
             |
          UDP Socket
             |
       Virtual Port 2
             |
        TAP Interface
            tap2
             |
             Host 2
        10.1.1.102
```

## Technologies Used

- C
- Linux system programming
- POSIX UDP sockets
- Linux TUN/TAP interfaces
- Pthreads
- Ethernet frame handling
- Linux network namespaces

## Project Structure

```text
layer2-virtual-switch/
├── virtualSwitch.c
├── virtualPort.c
├── tap_utils.c
├── tap_utils.h
├── sys_utils.h
├── setup.sh
├── Makefile
├── README.md
├── .gitignore
└── screenshots/
```

## Requirements

- Linux environment (Ubuntu or WSL2 with networking support)
- GCC compiler
- Make
- Linux TUN/TAP support
- iproute2
- Root privileges for network configuration

## Build

Compile the project using:

```bash
make
```

Alternatively, compile manually:

```bash
gcc -Wall -Wextra -pthread virtualSwitch.c -o virtualSwitch
gcc -Wall -Wextra -pthread virtualPort.c tap_utils.c -o virtualPort
```

## Testing

The project was tested using two isolated Linux network namespaces connected through a userspace virtual switch.

Host configuration:

| Component | IP Address |
|---|---|
| Host 1 TAP | 10.1.1.101 |
| Host 2 TAP | 10.1.1.102 |
| Virtual Switch UDP Port | 8080 |

Bidirectional connectivity was verified using ICMP ping tests.

**Host 1 to Host 2:**

```bash
sudo ip netns exec host1 ping -c 5 10.1.1.102
```

**Host 2 to Host 1:**

```bash
sudo ip netns exec host2 ping -c 5 10.1.1.101
```

Both tests achieved 5 successful replies out of 5 packets, with 0% packet loss.

The switch logs also demonstrated MAC address learning, unicast forwarding, and unknown-destination flooding.

## Demonstration

Watch the project demonstration:

🎬 [Watch Project Demonstration](https://gunjalmanocha.github.io/layer2-virtual-switch/)

The video demonstrates virtual host communication, Ethernet frame forwarding, and MAC address learning through the Layer 2 virtual switch.

## Learning Outcomes

- Understanding Linux TAP interfaces and virtual networking.
- Implementing UDP-based communication using POSIX sockets.
- Handling and forwarding Ethernet frames.
- Understanding MAC address learning and Layer 2 switching.
- Using multithreading with Pthreads.
- Testing network communication using Linux network namespaces.

## Scope and Limitations

This is an educational implementation of a simplified Layer 2 virtual switch inspired by the concepts behind virtual networking systems such as ZeroTier. It is not a complete ZeroTier implementation and does not implement its overlay-network control plane, encryption, authentication, or NAT traversal.

## Author

Developed as a systems programming and computer networking project.
