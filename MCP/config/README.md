# Example MCP configs

These are **portable templates** for when the opened folder **is** the Dock kit
(`${workspaceFolder}/MCP/dock_mcp.py`).

For a separate app project (kit elsewhere), run from the kit root:

```bat
python -I MCP/install.py --project path\to\your\app
```

That writes absolute paths to **this** kit into `.cursor/mcp.json`, `opencode.json`, etc.
These templates stay portable (`${workspaceFolder}`) for git / zip distribution.

| file | client |
|---|---|
| `cursor-workspace.json` | Cursor (kit = workspace) |
| `opencode.json` | OpenCode |
| `claude-mcp.json` | Claude Code |
| `vscode-mcp.json` | VS Code Copilot agent |
