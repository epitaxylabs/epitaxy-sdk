# Installing the Epitaxy MCP server

For AI agents that set this server up for a user. Nothing has to be downloaded, built or run locally: it is a hosted server.

- Address: `https://epitaxy.dev/mcp`
- Transport: streamable HTTP (not SSE, not stdio)
- Header, optional: `Authorization: Bearer <EPITAXY_API_KEY>`

## Steps

1. Ask the user if they have an Epitaxy API key.
   - **No key:** add the server without the header. Only the example firmware can run, 3 runs a day.
   - **With a key:** the user creates it at https://epitaxy.dev/account/ (free, 30 runs a month) and enters it themselves. Never invent
     a key, and never write one into a file that is committed.
2. Add the server to the client's MCP settings. In Cline:

   ```json
   {
     "mcpServers": {
       "epitaxy": {
         "type": "streamableHttp",
         "url": "https://epitaxy.dev/mcp",
         "headers": { "Authorization": "Bearer YOUR_API_KEY" }
       }
     }
   }
   ```

   Without a key, leave out `headers`.
3. Check it: call `list_boards`. It returns the boards that are online and their wired pins, and uses no run.
4. Optional: call `list_examples`, then `run_example` with one of them. This runs on a real board and uses one run.

Settings for other agents: https://epitaxy.dev/docs/agents/
