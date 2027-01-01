# Melody Real-Time WebSocket Chat App

A multi-room, real-time WebSocket chat application written in Melody with a native HTTP/1.1 + RFC 6455 WebSocket server extension (`ws_server.mdyext`), SQLite message/room persistence, a browser chat UI, and a Melody CLI WebSocket client.

## Architecture

- `chat-app/ws_server.c` (`chat-app/ws_server.mdyext`): Non-blocking single-process `select()` HTTP/1.1 + RFC 6455 WebSocket server extension for Melody (`melody_plugin_v1`).
- `chat-app/store.mdy`: SQLite schema (`rooms`, `messages`) and query helpers using Melody's built-in `sqlite` module.
- `chat-app/server.mdy`: Melody chat hub managing WebSocket sessions, rooms, presence, typing indicators, REST endpoints, and SQLite history.
- `chat-app/index.html`: Real-time browser chat UI with room switching, room creation, unread badges, live member lists, typing indicators, and automatic WebSocket reconnect.
- `chat-app/client.mdy`: Terminal Melody WebSocket client built with `http.ws_open`, `http.ws_send`, and `http.ws_read`.

## Build the WebSocket Extension

Windows (PowerShell + GCC):

```powershell
.\chat-app\build.ps1
```

Linux / macOS:

```bash
./chat-app/build.sh
```

## Run the Chat Server

```powershell
.\build\melody.exe run chat-app/server.mdy
```

Open `http://127.0.0.1:8796/` in two browser tabs to chat across clients in real time.

### Server Options

```powershell
.\build\melody.exe run chat-app/server.mdy --host 127.0.0.1 --port 8796 --db chat-app/chat.db --history 60
```

## Melody CLI Client Example

Send a message from Melody CLI to `#general`:

```powershell
.\build\melody.exe run chat-app/client.mdy --user CLIUser --room general --send "Hello from Melody!"
```

Stream live messages from `#general`:

```powershell
.\build\melody.exe run chat-app/client.mdy --user Watcher --room general --count 10
```
