# Drisa MCP

A Drisa runtime may load the shared MCP configuration from `config/mcp_servers.json`.
The configured remote servers are Cloudflare, GitHub and Supabase. Authentication is
OAuth and must be completed by the operator; credentials must not be committed.

The MCP layer is model-independent: the selected OpenAI-compatible provider remains
separate from tool discovery and execution. Runtime implementations should expose
these tools only after explicit user approval for write operations.
