# Robot Control and Logging Architecture

This document maps the data and control paths between the G4 DataCollector, H7 MainBoard, C0 SafetyController, and Control App. The diagrams describe the current firmware and app protocol; physical wiring and electrical levels should be confirmed against the board schematics.

## System overview

```mermaid
flowchart LR
    App["Control App<br/>Desktop UI, UDP, black-box viewer"]
    G4["G4 DataCollector<br/>Encoder sampling, FDCAN, debug VCP"]
    subgraph H7["H7 MainBoard"]
        CM4["CM4<br/>FDCAN bridge, sensor/PID data"]
        CM7["CM7<br/>Ethernet, UDP server, command dispatcher"]
        IPC["Shared memory + HSEM IPC"]
        CM4 <--> IPC
        IPC <--> CM7
    end
    C0["C0 SafetyController<br/>Power relay, RTC, FRAM logger"]
    FRAM[("FRAM<br/>up to 1,024 x 32-byte entries")]
    Robot["Motors, encoders, safety signals"]
    VCP["USB CDC VCP terminal"]

    App <-->|"UDP / Ethernet<br/>68-byte protocol messages<br/>H7 server port 8000"| CM7
    G4 <-->|"FDCAN FD + BRS<br/>G4→H7: 0x001 errors, 0x002 typed logs,<br/>0x101 info, 0x201 sensor data<br/>H7→G4: 0x202 data request"| CM4
    CM4 -->|"UART4<br/>64-byte H7→C0 command frame"| C0
    C0 -->|"USART2 / PC serial<br/>16-byte commands, 32-byte log entries<br/>115200 8N1"| App
    C0 --> FRAM
    FRAM --> C0
    CM7 -->|"Ethernet/UDP commands and telemetry"| Robot
    Robot -->|"motor and sensor I/O"| CM4
    G4 -. "DEBUG_PRINTF in DEBUG build" .-> VCP
```

### Responsibilities

- **G4** samples encoder data, reports it to the H7 on request, and sends human-readable info/error messages and typed G4 fault records over FDCAN. `DEBUG_PRINTF` also writes to its USB CDC VCP in debug builds.
- **H7 CM4** receives FDCAN frames. Sensor data feeds its control/PID path; G4 info/error text is passed to CM7 over shared memory and HSEM; G4 typed records are forwarded toward C0 over UART4.
- **H7 CM7** hosts the Ethernet/UDP endpoint, dispatches app commands to control handlers, returns telemetry/messages to the app, and sends H7-originated structured records to C0.
- **C0** receives H7 commands and log records, controls the power relay, maintains the time/RTC support, and writes persistent fixed-size log entries to FRAM. It serves log read/clear commands from the PC serial interface.
- **Control App** sends live control messages over UDP and separately connects to the C0 serial interface to handshake, read, and clear persistent logs. It decodes log codes 0–21 for display.

## Live control and telemetry

```mermaid
sequenceDiagram
    participant App as Control App
    participant CM7 as H7 CM7
    participant CM4 as H7 CM4
    participant G4 as G4
    participant HW as Robot hardware

    App->>CM7: UDP control datagram (68 bytes)
    CM7->>CM7: Decode function code; dispatch command
    CM7->>HW: Motor, PID, kinematics, or LED operation
    CM7-->>App: UDP ACK/NACK, info/error, or response

    CM4->>G4: FDCAN 0x202 request for sensor data
    G4-->>CM4: FDCAN 0x201 encoder/sensor data
    CM4->>CM4: Update axis positions and control state
    CM4->>CM7: Telemetry via shared memory + HSEM
    CM7-->>App: UDP telemetry datagram (68 bytes)

    G4-->>CM4: FDCAN 0x101 info or 0x001 error text
    CM4->>CM7: Text + CMD_WRITE_INFO / CMD_WRITE_ERROR over IPC
    CM7-->>App: UDP info/error message
```

The app's UDP socket listens on local port **8000** by default. The H7 CM7 binds its server to port **8000** and captures the app's source address/port as the reply endpoint. The app can fall back to another local port if 8000 is occupied; the H7 must then reply to that captured endpoint.

## Structured logging and FRAM retrieval

```mermaid
sequenceDiagram
    participant G4 as G4
    participant CM4 as H7 CM4
    participant CM7 as H7 CM7
    participant C0 as C0
    participant FRAM as C0 FRAM
    participant App as Control App

    G4->>CM4: FDCAN 0x002: 24-byte typed record
    CM4->>C0: UART4: 64-byte WRITE_LOG frame
    CM4->>CM7: H7/G4 PC text via shared-memory IPC
    CM7->>App: UDP info/error text

    CM7->>C0: UART4: 64-byte WRITE_LOG frame (H7-originated record)
    C0->>FRAM: Decode type and persist 32-byte entry

    App->>C0: USART2/PC serial: 16-byte HANDSHAKE / SEND_LOGS / SEND_LOGS_COUNT / CLEAR_LOGS command
    C0-->>App: One-byte handshake response, or stream of 32-byte log entries
    C0->>FRAM: Read/clear requested records
    FRAM-->>C0: Stored records
    C0-->>App: 32-byte entries; app decodes and displays typed details
```

The same append-only log type values and payload layouts are shared by the G4, H7, and C0:

| Code | Record |
|---:|---|
| 0–3 | Empty, power cut, text, emergency stop |
| 4–17 | H7 IP/network, UDP, SNTP/RTC, and core-start events |
| 18–21 | G4 I²C error, encoder magnet status, unknown FDCAN ID, invalid mux channel |

Structured records carry a 20-byte payload area. The on-wire FRAM entry is 32 bytes: sequence number, timestamp, level, type, reserved bytes, and payload. Text info/error messages sent to the app are a separate UDP path and are not themselves the typed FRAM records.

## C0 safety and time paths

```mermaid
flowchart LR
    H7["H7 CM4 / CM7"] -->|"UART4: CUT_POWER + source/reason"| C0["C0"]
    H7 -->|"UART4: SET_TIME"| C0
    Signals["H7/G4 alarm inputs<br/>and emergency-stop input"] --> C0
    C0 --> Relay["Power relay"]
    C0 --> RTC["RTC + external DS3231"]
    C0 -->|"Log power-cut / emergency-stop records"| FRAM[("FRAM")]
    C0 -->|"Log read/clear commands and returned entries"| App["Control App"]
```

## Interface and protocol reference

| Link | Protocol summary |
|---|---|
| G4 ↔ H7 CM4 | FDCAN-FD with bit-rate switching. Standard IDs: `0x001` error text, `0x002` typed log, `0x101` info text, `0x201` sensor data, `0x202` H7 request. |
| H7 CM4 ↔ H7 CM7 | Shared-memory mailbox with HSEM notification; commands identify telemetry, info, error, and control events. |
| Control App ↔ H7 CM7 | UDP, 68-byte messages, 4-byte header, 64-byte payload; H7 server port 8000. |
| H7 ↔ C0 | UART4, 115200 baud, 8N1; H7 sends 64-byte command frames for logs, power-cut requests, and time updates. |
| Control App ↔ C0 | USART2 / PC serial, 115200 baud, 8N1; 16-byte commands and streamed 32-byte entries. |
| G4 ↔ debug terminal | USB CDC VCP via `printf` when `DEBUG` is defined; independent of the app's UDP and C0 serial connections. |

## Source map

- G4 FDCAN IDs and logging: [`User_code/Inc/fdcan.h`](User_code/Inc/fdcan.h), [`User_code/Src/fdcan.c`](User_code/Src/fdcan.c)
- H7 FDCAN bridge: [`../../H7/MainBoard/CM4/User_code/Src/fdcan.c`](../../H7/MainBoard/CM4/User_code/Src/fdcan.c)
- H7 UART logging schema and transport: [`../../H7/MainBoard/Shared/Inc/blackbox.h`](../../H7/MainBoard/Shared/Inc/blackbox.h), [`../../H7/MainBoard/Shared/Src/blackbox.c`](../../H7/MainBoard/Shared/Src/blackbox.c)
- H7 IPC and UDP: [`../../H7/MainBoard/CM7/User_code/Src/ipc.c`](../../H7/MainBoard/CM7/User_code/Src/ipc.c), [`../../H7/MainBoard/CM7/NetXDuo/App/app_netxduo.c`](../../H7/MainBoard/CM7/NetXDuo/App/app_netxduo.c)
- C0 logging, FRAM, and PC serial commands: [`../../C0/SafetyController/User_code/Src/uart_h7.c`](../../C0/SafetyController/User_code/Src/uart_h7.c), [`../../C0/SafetyController/User_code/Src/log.c`](../../C0/SafetyController/User_code/Src/log.c), [`../../C0/SafetyController/User_code/Src/uart_pc.c`](../../C0/SafetyController/User_code/Src/uart_pc.c)
- App UDP and black-box protocols: [`../../Controll_App/Control_app_v1/Control_app_v1/Protocol/ProtocolCodes.cs`](../../Controll_App/Control_app_v1/Control_app_v1/Protocol/ProtocolCodes.cs), [`../../Controll_App/Control_app_v1/Control_app_v1/Protocol/BlackBoxProtocol.cs`](../../Controll_App/Control_app_v1/Control_app_v1/Protocol/BlackBoxProtocol.cs)
