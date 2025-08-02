# ESP Multi-login SSH Server

| Supported Targets | ESP32 | ESP32-C2 | ESP32-C3 | ESP32-C5 | ESP32-C6 | ESP32-H2 | ESP32-P4 | ESP32-S2 | ESP32-S3 |
| ----------------- | ----- | -------- | -------- | -------- | -------- | -------- | -------- | -------- | -------- |

## Overview

ESP Multi-login SSH Server is a robust SSH server implementation for ESP32 microcontrollers that provides secure remote shell access over network connections. Built on top of wolfSSH, the ESP-IDF console framework, and ESP-IDF VFS consoles, it offers an interactive command-line interface accessible via SSH protocol.  Multiple SSH login sessions are supported with independent stdio.

## Features

- 🔐 **Secure SSH Access**: Full SSH v2 protocol support with strong encryption via wolfSSH
- 🖥️ **Interactive Console**: Command history, auto-completion, and built-in help system
- 🌐 **Multi-Network Support**: WiFi (Station/AP modes) and Ethernet (ENC28J60/OpenEth)
- 🔑 **Flexible Authentication**: Password and public key authentication methods
- 🧵 **Multi-Threading**: Concurrent SSH sessions with proper resource management
- 💾 **Persistent History**: Optional command history storage in flash memory
- ⚡ **Low Resource Usage**: Optimized for ESP32's memory constraints

## Quick Start

### Prerequisites

- ESP32 development board or QEMU (see below)
- ESP-IDF v5.3.1 or later
- Network connection (WiFi or Ethernet)

### Installation

1. **Clone the repository:**
   ```bash
   git clone https://github.com/jlbrogdon/esp-multi-login-ssh-server.git
   cd esp-multi-login-ssh-server
   ```

2. **Set up ESP-IDF environment:**
   ```bash
   . $HOME/esp/esp-idf/export.sh
   ```

3. **Configure the project:**
   ```bash
   idf.py menuconfig
   ```
   [Example Configuration]
   Enable/disable command history storage

   [Example Connection Configuration]
   Configure network settings for WiFi or ethernet

4. **Build and flash:**
   ```bash
   idf.py -p /dev/ttyUSB0 flash monitor
   ```
   Replace `/dev/ttyUSB0` with your ESP32's serial port.

5. **Connect via SSH:**
   ```bash
   ssh jill@192.168.1.100 -p 22222
   # Default password: upthehill
   ```

## Configuration

### Network Setup

Configure your network connection in `main/include/ssh_server_config.h`:

```c
// WiFi Station Mode (connect to existing AP)
#define WOLFSSH_SERVER_IS_STA

// WiFi Access Point Mode (create hotspot)
// #define WOLFSSH_SERVER_IS_AP  

// Wired Ethernet via SPI
// #define USE_ENC28J60
```

### Authentication

Default users are defined in `ssh_server.c`:
- **Username:** `jill`, **Password:** `upthehill`
- **Username:** `jack`, **Password:** `fetchapail`

Public key authentication is also supported for enhanced security.

### Memory Configuration

Adjust stack sizes in `main/include/main.h` based on your requirements:

```c
// Multi-threaded mode (recommended)
#define SERVER_SESSION_STACK_SIZE (23 * 1024)

// Single-threaded mode (larger stack required)
// #define SERVER_SESSION_STACK_SIZE (153 * 1024)
```

## Usage

### Available Commands

Once connected via SSH, you can use various built-in commands:

```bash
esp32> help
help         Print the list of registered commands
free         Get the total size of heap memory available
restart      Restart the program
deep_sleep   Enter deep sleep mode with timer/GPIO wakeup
nvs_set      Set key-value pair in NVS storage
nvs_get      Get key-value pair from NVS storage
```

### Interactive Features

- **Command History**: Use ↑/↓ arrows to navigate through command history
- **Auto-completion**: Press `TAB` to auto-complete command names
- **Multi-line Support**: Long commands automatically wrap to new lines
- **Command Hints**: Get usage hints as you type

### Example Session

```bash
$ ssh jill@192.168.1.100 -p 22222
Password: upthehill

This is an example of ESP-IDF console component.
Type 'help' to get the list of commands.
Use UP/DOWN arrows to navigate through command history.
Press TAB when typing command name to auto-complete.

esp32> free
245760
esp32> nvs_set wifi ssid "MyNetwork"
esp32> nvs_get wifi ssid
MyNetwork
esp32> restart
```

## Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        ESP32 SSH Console                        │
├─────────────────────────────────────────────────────────────────┤
│  main.c - Application Entry Point & Initialization             │
├─────────────────────────────────────────────────────────────────┤
│  Network Layer (network.c)                                     │
│  ├── WiFi (Station/AP modes)                                   │
│  ├── Wired Ethernet (ENC28J60/OpenEth)                        │  
│  └── Time Synchronization (NTP)                               │
├─────────────────────────────────────────────────────────────────┤
│  SSH Server Layer (ssh_server.c)                              │
│  ├── wolfSSH Integration                                       │
│  ├── Authentication (Password/Public Key)                     │
│  ├── Session Management                                        │
│  └── Threading Support                                         │
├─────────────────────────────────────────────────────────────────┤
│  Console Layer (console.c)                                    │
│  ├── ESP Console Framework                                     │
│  ├── Command Registration                                      │
│  ├── Line Editing (linenoise)                                 │
│  └── Command History                                           │
├─────────────────────────────────────────────────────────────────┤
│  VFS Integration (ssh_vfs_console.c)                          │
│  ├── Virtual File System for SSH                              │
│  ├── STDIO Redirection                                        │
│  └── Thread-Local Storage Management                          │
└─────────────────────────────────────────────────────────────────┘
```

## Extending the Project

### Adding Custom Commands

1. **Create command handler:**
   ```c
   static int my_command_handler(int argc, char **argv) {
       printf("Hello from custom command!\n");
       return 0;
   }
   ```

2. **Register the command:**
   ```c
   esp_console_cmd_t cmd = {
       .command = "mycmd",
       .help = "My custom command",
       .func = &my_command_handler,
   };
   ESP_ERROR_CHECK(esp_console_cmd_register(&cmd));
   ```

### Adding Network Interfaces

1. Implement network detection in `network.c:NoEthernet()`
2. Add initialization code in `network.c:network_init()`
3. Update configuration headers accordingly

## Security Considerations

- **Change default passwords** before deploying to production
- **Use public key authentication** for enhanced security
- **Enable firewall rules** to restrict SSH access
- **Regular updates** of wolfSSL/wolfSSH libraries
- **Monitor resource usage** to prevent DoS attacks

## Troubleshooting

### Common Issues

| Issue | Solution |
|-------|----------|
| Connection refused | Check network configuration and IP address |
| Authentication failed | Verify username/password or SSH keys |
| Stack overflow | Increase `SERVER_SESSION_STACK_SIZE` |
| Out of memory | Monitor heap usage with `free` command |
| Slow performance | Reduce concurrent session limit |

### Debug Options

Enable debug logging in `menuconfig`:
```
Component config → wolfSSL → Debug → Enable wolfSSL debug
Component config → wolfSSH → Debug → Enable wolfSSH debug
```

### QEMU Debugging/Testing

For development and testing:
Configure the project for CONFIG_EXAMPLE_USE_OPENETH=y to allow for 
debugging/testing with QEMU
```bash
idf.py qemu --qemu-extra-args '-nic user,model=open_eth,hostfwd=tcp::22222-:22222' --gdb monitor

(in another terminal)
idf.py gdb
```

## Performance

| Metric | Value |
|--------|-------|
| Memory Usage (baseline) | ~180KB RAM |
| Memory per SSH session | ~25KB additional |
| Concurrent sessions | 2-4 typical (depends on available RAM) |
| Network latency | <100ms (local network) |
| Supported ESP32 variants | All ESP32 family chips |

## Dependencies

- **ESP-IDF**: v4.4 or later
- **wolfSSL**: Embedded SSL/TLS library
- **wolfSSH**: SSH library for embedded systems
- **linenoise**: Line editing library
- **argtable3**: Command-line argument parsing

## Contributing

We welcome contributions! Please:

1. Fork the repository
2. Create a feature branch
3. Make your changes with proper documentation
4. Add tests if applicable
5. Submit a pull request

See our [Contributing Guidelines](CONTRIBUTING.md) for more details.

## License

This project is licensed under the GNU General Public License v3.0 - see the [LICENSE](LICENSE) file for details.

## Support

- **Issues**: [GitHub Issues](https://github.com/wolfSSL/wolfssh/issues)
- **Documentation**: [wolfSSH Manual](https://www.wolfssl.com/documentation/manuals/wolfssh/)
- **Community**: [wolfSSL Forums](https://www.wolfssl.com/forums/)

## Acknowledgments

- wolfSSL Inc. for the excellent wolfSSH library (also see: https://github.com/wolfSSL/wolfssh-examples/tree/main/Espressif/ESP32/ESP32-SSH-Server)
- Espressif Systems for the ESP-IDF framework
- The open-source community for various supporting libraries
