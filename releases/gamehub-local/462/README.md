# ZhiThemes Game Hub Local (462)

For PS5 system software 13.20. Game Hub reads trophy recommendations locally while keeping the profile's PSN state for PS5Upload Play.

1. Restart the PS5 and launch this ELF. Select a ZhiThemes theme and keep **Game page → Hide sections → Hide activities** off.
2. Open the game page, scroll down and check the trophy row. Check **PS5Upload → Play** on the same profile.
3. See `HUBLOCAL` in `/data/ZhiThemes/Logs/zhithemes.log` for the number of cards.

The PC tests cover the Game Hub request and the section visibility rules. Console behavior and Remote Play are pending verification. The Control Center trophy card is outside this build's scope.

The diagnostic code and packaging script in this directory apply to the pinned [462 build](../../462/ZhiThemes.elf). The original project and this source are distributed under [GPL-3.0](../../../LICENSE).
