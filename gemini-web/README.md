# Gemini 3.8 Flash Web App in Melody

A local web interface and Melody HTTP backend for calling the Google Gemini Interactions API (`https://generativelanguage.googleapis.com/v1beta/interactions`) with `models/gemini-3.8-flash`, `google_search` grounding, and configurable `thinking_level`.

## Quick Start

1. Set your API key in PowerShell (or copy `gemini-web/.env.example` to `gemini-web/.env` and set `GEMINI_API_KEY`):

   ```powershell
   $env:GEMINI_API_KEY = "YOUR_KEY_HERE"
   ```

2. Run the Melody server from the repository root (requires a Melody build with libcurl HTTPS support, which `build\melody.exe` already includes):

   ```powershell
   .\build\melody.exe run gemini-web/server.mdy
   ```

3. Open http://127.0.0.1:8795/ in your browser. You can also enter or override the API key directly in the UI sidebar (kept only in browser session memory).

## Options

```powershell
.\build\melody.exe run gemini-web/server.mdy --port 8795 --model models/gemini-3.8-flash --thinking medium --max-tokens 65536 --timeout 120000
```
