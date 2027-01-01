#pragma once

/*
 * The game's files inside its installed title ("one NSP"): an add-on content
 * of the title (title ID + 0x1001) whose RomFS holds
 *
 *   romfs.img                the game's whole RomFS as one image (o2n/romfs.h)
 *   updates/<version>/exefs  the game's program
 *   shaders.pack, shaders.fix.pack, shaders.prekey
 *   folder.txt               the game's folder under games/
 *   sd/                      small files put on the SD card where missing
 *
 * The title's own program stays small and can be updated without it: a second
 * add-on content (title ID + 0x1002), a few hundred MB, goes with each version
 * of the program and is used only with that one. It holds
 *
 *   build.txt                the program's build ID, as its log names it
 *   shaders.fix.pack         before the card's
 *   mod.<name>.pack          mods/<name>.pack
 *   sd/                      as above
 *   sdnew/                   the same, but put over the card's at the first
 *                            start of a version (the old one: <name>.antes)
 *
 * It works without the first one too, over a game that is on the SD card.
 * Settings, logs and anything the player changes stay on the SD card.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define O2N_BUNDLE_DEV "o2nd"
#define O2N_BUNDLE_ROOT O2N_BUNDLE_DEV ":"
#define O2N_BUNDLE_IMAGE "romfs.img"

/* Mounts the add-on content of title pid, if it is installed and complete.
   Before the log is open: o2n_bundle_log says later what happened. */
bool o2n_bundle_start(uint64_t pid);
bool o2n_bundle_on(void);
/* Either content is installed, used or not. */
bool o2n_bundle_any(void);
/* The second content (this program's: build), if it is installed. */
bool o2n_bundle_extra_start(uint64_t pid, const char *build);
/* A mod's pack in it: the storage, where the pack starts and its size. */
bool o2n_bundle_mod(const char *name, uint32_t *session, uint32_t *object, uint64_t *base,
                    uint64_t *size);
void o2n_bundle_log(void);
/* The folder it names, and its sd/ files copied to dir where missing. */
bool o2n_bundle_folder(char *out, size_t outsz);
uint32_t o2n_bundle_seed(const char *dir);
/* romfs.img: the storage's session and domain object, where the image
   starts in the storage and its size. */
bool o2n_bundle_image(uint32_t *session, uint32_t *object, uint64_t *base, uint64_t *size);
/* dir/name into path; the bundle's name instead when it is mounted and
   either `first` is set or the card has no such file. */
bool o2n_bundle_path(char *path, size_t pathsz, const char *dir, const char *name, bool first);
