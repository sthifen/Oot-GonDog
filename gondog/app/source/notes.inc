// English summaries for known releases. Keep new releases in their original language.
static std::vector<core::Note> english_notes(const std::string& tag, const std::vector<core::Note>& original) {
    if (!gd_en) return original;
    if (tag == "prueba202") return {
        {'h', "Start with Aventura, the recommended preset"},
        {'p', "Aventura checks which area you’re in and adjusts the picture by itself: sharper underwater and indoors, lighter in the big fields. On our Switch it runs at 26–29 FPS in handheld mode."},
        {'p', "New installs already start with it. If you had the game before, press + and − together while playing and pick it at the top, under Quality."},
        {'h', "What’s new"},
        {'-', "Six presets in order: Minimum, Performance, Medium, Aventura, Extreme and TV. A line below tells you what each one does."},
        {'-', "Fine settings stay closed so they’re out of the way. Open them to change things one by one."},
        {'-', "Minimum has the smallest picture and almost no plants, for speed above all."},
        {'-', "New options for fog, leaves and grass, and distant objects in handheld mode."},
        {'-', "Houses and shadows no longer vanish at the edges of the screen."},
        {'-', "Fixed: shaking leaves and bushes, black plants, a dark Link, and columns of white dots."},
        {'-', "More memory for the game: about 300 MiB. On our Switch, Performance went from 19–21 to 26–29 FPS."},
        {'-', "Fewer hitches: the game reads ahead and tidies memory in quiet moments."},
        {'h', "No computer needed for the shaders"},
        {'p', "Open Prepare and select Set up everything. GonDog makes the shaders from your own copy, on the Switch. Keep it plugged in."},
        {'p', "They come in two parts. The first takes about an hour and a half, and then you can play. The other takes about as long and is for places you rarely visit. Those times are estimates. Press B to pause and continue another day. If you already had shaders from an earlier version, GonDog keeps the ones that didn’t change."},
        {'h', "Battery life"},
        {'p', "While you play, the CPU runs at 1785 MHz and the GPU at 614 MHz in handheld mode or 921 MHz when docked. It uses more battery and gets warmer. To turn that off, delete cpu_mhz, gpu_mhz and gpu_mhz_docked from game.ini."},
        {'h', "Known issues"},
        {'-', "Some floors show thin black lines."},
        {'-', "The graphics menu inside Zelda is only in Spanish for now."},
        {'-', "You may notice hitches during the first seconds in a new area."},
        {'-', "Extreme is very heavy: 15–20 FPS."},
        {'-', "Don’t keep Swiscord open while you play: our test Switch froze twice with it."},
        {'-', "If something goes wrong, select Report before you play again. You can go back to Build 130 under Versions."}};
    if (tag == "prueba130") return {
        {'h', "Graphics settings"},
        {'p', "Press + and − together while playing to open the graphics menu. Your Switch remembers separate settings for handheld and docked play. The first time you dock it, try the Docked preset."},
        {'-', "Under Display, adjust resolution, sharpness and frame generation. The pause and equipment screens now look sharper in Fast mode."},
        {'-', "Under Environment, choose how far away trees and objects appear. The Distant plants setting has no effect with the current public shaders."},
        {'-', "Under Character, choose a model and textures. Restart Zelda to apply those changes."},
        {'h', "If Zelda won’t start"},
        {'p', "If you copied files 3 and 4 to the SD card and Zelda stopped working, open Prepare and select Repair. If a file is damaged, GonDog will tell you which one to replace."},
        {'h', "Playing as Malon and adding textures"},
        {'p', "Open Prepare and select Set up everything. GonDog uses your copy of Zelda to add Malon, high-resolution textures for Link and sharper ground textures. You’ll need about 540 MB of free space on the SD card."},
        {'p', "GonDog compresses textures after adding the extras. Back up romfs.o2n-image on your computer first. If you’ve already compressed the textures, you can still add Malon."},
        {'p', "For the remaining textures, select the button in Prepare and open the address shown on your Switch on your computer. Drag the requested original files onto the page, together or one at a time. Don’t copy them to the SD card."},
        {'h', "Performance and battery life"},
        {'p', "This build raises the CPU clock to 1785 MHz and the GPU clock to 614 MHz in handheld mode or 921 MHz when docked. Your Switch may get warmer and use more battery power. The settings in game.ini are cpu_mhz, gpu_mhz and gpu_mhz_docked."},
        {'p', "Rebuild the fast shaders even if you made them for Build 100. The new shaders raised the team’s frame rate in Dodongo’s Cavern from 6 to 28–30 FPS. The Python tool for Windows and Linux is in gondog/sthifen/shaders-rapidos."},
        {'p', "With experimental shaders, the team measured 27–28 FPS using Performance in handheld mode. When docked, they saw 27–30 FPS with Docked and 16–19 FPS with Extreme. The public shaders may be slower."},
        {'h', "Known issues"},
        {'-', "You may see gaps in the ground or brief slowdowns as areas load. The team also reported freezes while Swiscord was running."},
        {'-', "If Zelda crashes after you change presets, close the game. Move menu.txt and menu-dock.txt out of the game folder to reset both presets. Keep the files as a backup."},
        {'-', "If the problem continues, select Report before you play again. You can switch back to Build 100 under Versions."}};
    if (tag == "prueba100") return {
        {'h', "Changing graphics settings"},
        {'p', "Press + and − together during play. If the map opens, close it and try again. The game keeps running while the menu is open."},
        {'p', "Press left or right on the D-pad to switch presets. Press down to adjust individual settings. Press B or press + and − together again to save and close the menu."},
        {'-', "Performance starts at 546×307. Balanced raises the resolution to 640×360."},
        {'-', "Quality runs at 768×432 with leaf shadows. Extreme runs at 1024×576 and shows all plants."},
        {'p', "If Zelda crashes, close it and move menu.txt out of the game folder to reset the preset."},
        {'h', "Performance and known issues"},
        {'p', "Frame generation is off by default. With fast shaders and compressed textures, the team measured 28.8 FPS with higher clock speeds and about 20 FPS at standard speeds."},
        {'p', "Some trees and a chair may disappear. Expect slowdowns when loading new areas. Close Swiscord before playing. If you see purple textures and haven’t compressed them yet, try texture_astc_min = 256 in game.ini."},
        {'p', "If something goes wrong, select Report before you play again."}};
    if (tag == "prueba090") return {
        {'p', "This build fixes red water and reduces memory use for outdoor lighting. In testing, lighting data for 31 areas shrank from 213 MB to 115 MB. The team also completed one trip up and down the volcano without a crash."},
        {'p', "If GitHub limits requests, GonDog can load a backup copy of the version list. If compression stops, reopen GonDog to finish. You can’t undo compression in the app."},
        {'p', "Expect frame rates similar to Build 80. Some objects may disappear. Close Swiscord before playing and report any problems before starting another session."}};
    if (tag == "prueba80") return {
        {'p', "This build combines the FPS and test versions. It hides distant trees and small objects and compresses textures further to save memory."},
        {'p', "With custom shaders, the team measured 15–20 FPS at standard clock speeds and 20–24 FPS at higher speeds. Frame rates dipped to 9–14 FPS while loading."},
        {'p', "Zelda may still crash when you enter a new area. If it does, select Report before you play again."}};
    if (tag == "prueba74") return {
        {'p', "This build fixes a crash in Builds 71 and 72 when the GPU draws foliage. The fix requires the updated NSP. Changing the settings alone won’t fix the crash."},
        {'p', "The game now limits texture memory to 768 MiB and lets you adjust grass density. Large areas may still run out of memory. At release, the team had only tested this build on PC."}};
    if (tag == "prueba72") return {{'p', "Use a newer build if possible. This build frees up space by unloading shaders, but Zelda may still crash when loading large areas."}};
    return original;
}
