RT-950 emulator (headless, MCP server) for the CEC Dock app kit.
Needs the .NET 8 Desktop Runtime (x64): https://dotnet.microsoft.com/download/dotnet/8.0
spiflash.bin / mcu_bank2.bin are generated stand-in factory images (own fonts, glyphs, icons), not a dump of a radio.
Used by sdk/tools/docktest.py and the MCP server in MCP/ (Rt950Cli.exe --mcp).

CECRT950AppDev.exe (work17): the app developer's emulator with a window - the newest Dock (firmware\CECRT950ProBase.BTF) starts
at once; Run app... / Auto-run put your .cpk from the PC on the screen without a key press; --app X.cpk, --mcp for AI agents.
See CECRT950AppDev.md.
