# 🦙 Llama Chat

A chat app for [Ollama](https://ollama.com) with hidden thinking, a live HTML preview, file attachments and saved chats.

## How auto-update works
- `app.html` is the app. `version.txt` holds its version number.
- When `Llama Chat.exe` starts, the app compares its own `APP_VERSION` with `version.txt`. If the number here is higher, the launcher downloads `app.html` into `%LOCALAPPDATA%\LlamaChat\` and reloads.

## Shipping an update
1. Edit `app.html` and raise `const APP_VERSION = N;`
2. Put the same number in `version.txt`
3. Push to the `llama-chat` branch

## Building the launcher (from Linux)
```
x86_64-w64-mingw32-windres app.rc -O coff -o app.res   # needs app.html copied next to app.rc
x86_64-w64-mingw32-gcc -O2 -s -mwindows main.c app.res -o "Llama Chat.exe" -lws2_32 -lshell32 -lwininet
```
