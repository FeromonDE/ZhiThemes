# ZhiThemes Control Center Local (462)

For PS5 system software 13.20. This build selects the system's local trophy card manager for Control Center. It includes the local trophy row in Game Hub and keeps the existing profile sign-in settings for PS5Upload Play.

1. Restart the PS5 and launch this ELF. Select a ZhiThemes theme and leave **Hide activities** turned off.
2. Launch a game and press **PS**. Check the trophy card, the Game Hub row, and **PS5Upload → Play** on the same profile.
3. If the card is missing, look for `CCLOCAL` or `RunScript` with `NPXS40003` in ZhiThemes' log.

The module route, offline card selection, and Game Hub were tested on a PC. Console behavior and Remote Play are pending verification.

The source files and reproducible packaging script in this directory apply to the pinned [Game Hub Local build](../../gamehub-local/462/ZhiThemes-462-GameHub-Local.elf). The original project and this source are distributed under [GPL-3.0](../../../LICENSE).
