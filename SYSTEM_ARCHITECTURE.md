# Robot Control and Logging Architecture

This document maps the data and control paths between the G4 DataCollector, H7 MainBoard, C0 SafetyController, and Control App. The diagrams describe the current firmware and app protocol; physical wiring and electrical levels should be confirmed against the board schematics.

## System overview

![System overview](docs/diagrams/system-overview.svg)

### Responsibilities

- **G4** samples encoder data, reports it to the H7 on request, and sends human-readable info/error messages and typed G4 fault records over FDCAN. `DEBUG_PRINTF` also writes to its USB CDC VCP in debug builds.
- **H7 CM4** receives FDCAN frames. Sensor data feeds its control/PID path; G4 info/error text is passed to CM7 over shared memory and HSEM; G4 typed records are forwarded toward C0 over UART4.
- **H7 CM7** hosts the Ethernet/UDP endpoint, dispatches app commands to control handlers, returns telemetry/messages to the app, and sends H7-originated structured records to C0.
- **C0** receives H7 commands and log records, controls the power relay, maintains the time/RTC support, and writes persistent fixed-size log entries to FRAM. It serves log read/clear commands from the PC serial interface.
- **Control App** sends live control messages over UDP and separately connects to the C0 serial interface to handshake, read, and clear persistent logs. It decodes log codes 0–21 for display.

## Live control and telemetry

![Live control and telemetry flow](docs/diagrams/live-control.svg)

The app's UDP socket listens on local port **8000** by default. The H7 CM7 binds its server to port **8000** and captures the app's source address/port as the reply endpoint. The app can fall back to another local port if 8000 is occupied; the H7 must then reply to that captured endpoint.

## Structured logging and FRAM retrieval

![Structured logging and FRAM retrieval flow](docs/diagrams/logging-and-fram.svg)

The same append-only log type values and payload layouts are shared by the G4, H7, and C0:

| Code | Record |
|---:|---|
| 0–3 | Empty, power cut, text, emergency stop |
| 4–17 | H7 IP/network, UDP, SNTP/RTC, and core-start events |
| 18–21 | G4 I²C error, encoder magnet status, unknown FDCAN ID, invalid mux channel |

Structured records carry a 20-byte payload area. The on-wire FRAM entry is 32 bytes: sequence number, timestamp, level, type, reserved bytes, and payload. Text info/error messages sent to the app are a separate UDP path and are not themselves the typed FRAM records.

## C0 safety and time paths

![C0 safety and time paths](docs/diagrams/c0-safety-time.svg)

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
