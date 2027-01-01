// Ocarina of Time: the Tree and leaf distance row. Source of
// patches/87-foliage-scene-distance.ini: run scripts/o2n_cave.py on this
// file after a change.
//
// The Foliage distance row (85) lowers the defaults of the game's foliage
// LOD setting, so a scene that sets its own distances (Kokiri Forest and
// others, LodSetting_hh in their ResFoliageScene file) does not change.
// main+0x567c80 reads the setting in force for the trees and leaves it draws,
// a scene's own or the default. At main+0x5692b8 all six values are in
// registers: s8 (+0x44), s9 (+0x40), s11 (+0x38), s12 (+0x3c), s13 (+0x50)
// and s0 (+0x54). They are scaled here alike. s1 is written before it is
// read on every path from here, and w8 is what the replaced load writes.
// With row 85 also at Half, scenes without their own values get a quarter.
//! base = 0x220
//! option = trees:game on Tree and leaf distance: Game's choice
//! option = trees:far off Tree and leaf distance: Three quarters
//! option = trees:half off Tree and leaf distance: Half
//! option = trees:quarter off Tree and leaf distance: Quarter
//! note = trees:far Trees and leaves turn simpler at three quarters of the distance, in every place
//! note = trees:half Trees and leaves turn simpler at half the distance, in every place
//! note = trees:quarter Trees and leaves turn simpler at a quarter of the distance, in every place
//! patch = @trees:far main+0x5692b8 0x39407788 b:{far} Foliage: the scene's distances too
//! patch = @trees:half main+0x5692b8 0x39407788 b:{half} Foliage: the scene's distances too
//! patch = @trees:quarter main+0x5692b8 0x39407788 b:{quarter} Foliage: the scene's distances too
    .text
    .p2align 4
far:
    fmov    s1, #0.75
    b       scale
half:
    fmov    s1, #0.5
    b       scale
quarter:
    fmov    s1, #0.25
scale:
    fmul    s0, s0, s1
    fmul    s8, s8, s1
    fmul    s9, s9, s1
    fmul    s11, s11, s1
    fmul    s12, s12, s1
    fmul    s13, s13, s1
    ldrb    w8, [x28, #29]         // the replaced instruction
    b       main_5692bc
