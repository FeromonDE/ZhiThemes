# ZhiThemes Game Hub Trace (462)

Diagnostic build for PS5 system software 13.20. It logs which profile and mode Game Hub uses for its recommendations query, whether the section is created, and the number of cards or the error code. It logs no full Account ID, sign-in credentials, or raw response.

1. Restart the PS5 and launch this build. Use an active ZhiThemes theme with **Game page → Hide sections → Hide activities** turned off.
2. Open the same game's hub on two profiles. Scroll down to the activities area and allow 10–15 seconds on each profile.
3. Read the `HUBTRACE` lines in `/data/ZhiThemes/Logs/zhithemes.log`. Debug mode is optional.
4. Restart the PS5 before launching the regular build again.

The diagnostic covers the Game Hub row. The Control Center trophy card uses a separate screen. The JavaScript and sample responses were tested on a PC. Console execution has yet to be verified.

This build replaces the embedded theme JavaScript in the catalog's [ZhiThemes 462](../../462/ZhiThemes.elf). The diagnostic source and reproducible packaging script are in this directory. The base source is [ZhiThemes](https://github.com/FeromonDE/ZhiThemes/tree/update/upstream-2026-11-23), distributed under [GPL-3.0](../../../LICENSE).
