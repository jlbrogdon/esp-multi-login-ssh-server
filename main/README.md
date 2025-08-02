# ESP-IDF SSH Console - Main Directory Documentation

## Project Overview

This project implements an SSH server with interactive console capabilities for ESP32 microcontrollers. It combines the wolfSSH library with the ESP-IDF console framework to provide secure remote access to an ESP32 device over SSH protocol.

The main directory contains the core application logic that orchestrates network connectivity, SSH server functionality, and console command processing.

## Architecture Overview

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

## Key Components

### 1. Application Entry Point (`main.c`)
- **Purpose**: Main application initialization and orchestration
- **Key Functions**:
  - `app_main()`: Primary entry point that initializes all subsystems
  - System initialization (console, SSH VFS, network)
  - wolfSSH initialization
  - SSH server task creation
  - Main heartbeat loop

### 2. Network Management (`network.c`)
- **Purpose**: Handles all network connectivity options
- **Supported Networks**:
  - WiFi Station mode (connects to existing AP)
  - WiFi Access Point mode (creates hotspot)
  - Wired Ethernet via ENC28J60 SPI module
  - OpenEth Ethernet interface
- **Features**:
  - Automatic network detection and initialization
  - NTP time synchronization
  - Network status monitoring

### 3. SSH Server (`ssh_server.c`)
- **Purpose**: Implements secure SSH server functionality
- **Key Features**:
  - Multi-client support with threading
  - Password and public key authentication
  - Non-blocking I/O operations
  - Session management
  - Built-in user database with hashed credentials
- **Authentication**:
  - Sample users: `jill:upthehill`, `jack:fetchapail`
  - Support for both RSA and ECC keys
  - SHA256-based password hashing

### 4. Console System (`console.c`)
- **Purpose**: Interactive command-line interface
- **Features**:
  - Command registration and execution
  - Line editing with history
  - Auto-completion and hints
  - Command history persistence (optional)
- **Built-in Commands**:
  - System commands (restart, memory info, sleep modes)
  - NVS (Non-Volatile Storage) commands
  - Help system

### 5. VFS Integration (`ssh_vfs_console.c`)
- **Purpose**: Bridges SSH streams with standard I/O
- **Key Features**:
  - Virtual File System driver for SSH
  - STDIO redirection (stdin/stdout/stderr)
  - Thread-local storage for per-session context
  - Line ending translation (LF ↔ CRLF)
  - Semaphore-based access control

## Configuration and Build

### Threading Configuration
The project supports two threading modes:

1. **WOLFSSH_TEST_THREADING** (Multi-threaded)
   - Uses pthread for SSH sessions
   - Requires `CONFIG_PTHREAD_TASK_STACK_SIZE_DEFAULT ≥ 20096`
   - Recommended for production use

2. **SINGLE_THREADED**
   - Single-threaded operation
   - Requires larger stack sizes (`SERVER_SESSION_STACK_SIZE = 23KB+`)
   - Simpler but less scalable

### Memory Requirements
- **Main Task Stack**: 4KB (configurable via `CONFIG_ESP_MAIN_TASK_STACK_SIZE`)
- **SSH Session Stack**: 23KB (multi-threaded) or 153KB+ (single-threaded)
- **Console Buffer**: 1KB for line editing

### Network Configuration
Configure via `ssh_server_config.h`:
- `WOLFSSH_SERVER_IS_STA`: WiFi Station mode
- `WOLFSSH_SERVER_IS_AP`: WiFi Access Point mode  
- `USE_ENC28J60`: Wired Ethernet via SPI
- `CONFIG_EXAMPLE_USE_OPENETH`: OpenEth interface

## Security Features

### Cryptographic Support
- **Symmetric**: AES, ChaCha20-Poly1305
- **Asymmetric**: RSA-2048, ECC P-256/P-384
- **Hash**: SHA-256, SHA-384, SHA-512
- **Key Exchange**: DH, ECDH

### Authentication
- Password-based authentication with SHA-256 hashing
- Public key authentication (RSA/ECC)
- Built-in user database (extensible)
- Support for multiple concurrent sessions

## Usage Examples

### Basic SSH Connection
```bash
ssh jill@192.168.1.100 -p 22222
# Password: upthehill
```

### Available Console Commands
```
esp32> help
help         Print the list of registered commands
free         Get the total size of heap memory available  
restart      Restart the program
deep_sleep   Enter deep sleep mode
nvs_set      Set key-value pair in selected namespace
nvs_get      Get key-value pair from selected namespace
```

## Error Handling and Debugging

### Common Issues
1. **Stack Overflow**: Increase `SERVER_SESSION_STACK_SIZE`
2. **Memory Exhaustion**: Monitor heap with `free` command
3. **Network Connectivity**: Check WiFi credentials or Ethernet wiring
4. **SSH Authentication**: Verify username/password combinations

### Debug Features
- Compile-time debug flags: `DEBUG_WOLFSSL`, `DEBUG_WOLFSSH`
- Runtime logging with ESP_LOG macros
- Stack high-water mark monitoring
- SSH connection statistics via `dump_stats()`

## Performance Characteristics

### Memory Usage
- **Baseline**: ~180KB RAM for basic operation
- **Per SSH Session**: ~25KB additional RAM
- **Concurrent Sessions**: Limited by available heap memory

### Network Performance
- **Throughput**: Depends on ESP32 model and network interface
- **Latency**: Sub-100ms for local network connections
- **Concurrent Users**: 2-4 typical, more possible with sufficient RAM

## Extension Points

### Adding Custom Commands
1. Create command handler function
2. Define argument structure using argtable3
3. Register command with `esp_console_cmd_register()`
4. Add registration call to `console_system_init()`

### Network Interface Support
1. Implement network detection in `NoEthernet()`
2. Add initialization code in `network_init()`
3. Update configuration headers

### Authentication Backends
1. Modify `wsUserAuth()` function
2. Implement custom user lookup
3. Add new authentication types if needed

## Dependencies

### ESP-IDF Components
- Console framework
- NVS (Non-Volatile Storage)
- WiFi/Ethernet drivers
- FreeRTOS
- VFS (Virtual File System)

### External Libraries
- **wolfSSL**: Cryptographic library
- **wolfSSH**: SSH protocol implementation
- **linenoise**: Line editing library
- **argtable3**: Command-line argument parsing

## Testing and Validation

### Unit Tests
- Console command parsing
- Network initialization sequences
- SSH authentication flows

### Integration Tests  
- End-to-end SSH connections
- Multi-user concurrent access
- Network failover scenarios
- Extended operation stress tests

## Troubleshooting Guide

### Connection Issues
1. Verify network configuration and connectivity
2. Check SSH port accessibility (default: 22222)
3. Confirm firewall settings
4. Validate ESP32 IP address assignment

### Performance Issues
1. Monitor heap memory usage
2. Check for stack overflow conditions
3. Verify adequate task stack sizes
4. Consider reducing concurrent session limits

### Security Considerations
1. Change default passwords in production
2. Implement proper key management
3. Consider certificate-based authentication
4. Regular security updates for wolfSSL/wolfSSH

This documentation provides a comprehensive overview of the ESP-IDF SSH Console project architecture, implementation details, and usage guidelines.
