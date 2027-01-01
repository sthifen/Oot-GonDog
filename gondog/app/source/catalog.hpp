#pragma once
// Mods que GonDog baja y agrega con un botón. Cada uno es de su autor, y su ficha deja bajarlo e instalarlo, pero para
// repartirlo hay que pedirle permiso: por eso GonDog no los trae, y cada quien los baja de la página de su autor.
// Se comprueba que el archivo sea el que se probó; si el autor lo cambió, se avisa y se agrega a mano.
#include <cstdint>

struct Offer {
    int page;      // gamebanana.com/mods/<page>
    int file;      // gamebanana.com/dl/<file>
    uint32_t size;
    const char* sha;
    bool extra;    // va en Extras (se suma) o en Modelo (uno a la vez)
    const char *es, *en; // el nombre: 18 letras como mucho
    const char* by;
    const char *what_es, *what_en;
    const char* pic; // una foto de su página: images.gamebanana.com/img/ss/mods/<pic>
};
inline const Offer kOffers[] = {
    {737634, 1884542, 3380565, "f48df2b1fa445b83a2103622118e12de632003e28f37d63cc17f80a69619eb9f", false, "Link N64", "N64 Link", "Walfou",
     "Link adulto y niño con el cuerpo de Nintendo 64. Con las túnicas no cambia de color.", "Adult and young Link with their Nintendo 64 bodies. Tunics do not change their color.",
     "6aef9a1004308.jpg"},
    {741655, 1918121, 12607262, "c9389fc2c73b835ddaf621d8194434e461deeef617380591b60e325d908f2138", false, "Link 1998", "1998 Link", "HugAMuffin",
     "Link adulto y niño como en los dibujos de 1998: orejas largas, sin chaleco ni adornos en las túnicas.", "Adult and young Link as in the 1998 artwork: long ears, no vest and plain tunics.",
     "530-90_6b1261998ef09.jpg"},
    {740378, 1888725, 6551676, "39b34a537c13514b3a08a7f08db8e81f80ce21d660191238ee9b5b93bbdd1b03", false, "Link de Tosca", "Tosca's Link", "xTosca",
     "Cara más angulosa de adulto, un niño que se ve de su edad y ropa de tela.", "A sharper face for adult Link, a young Link who looks his age, and cloth clothing.",
     "530-90_6af8129e3e929.jpg"},
    {750933, 1918922, 7664205, "b276fccbf861a73395c552ba3e915beffda4fb084ffc16645b837f4b64a74d4f", false, "Link niño clásico", "Classic Young Link", "Gagou",
     "Cambia solo la cara de Link niño, para que se parezca a la de siempre.", "Only changes young Link’s face, closer to the one you remember.",
     "530-90_6b1321d2d9934.jpg"},
    {751190, 1956162, 21357493, "13b6f99b5eae152b96d29e8f7cbde82b4e8438b1c169268f9b0a028fb72cc93c", true, "Equipo 1998", "1998 Gear", "HugAMuffin",
     "Espadas, escudos, arco, gancho, martillo, botas, ocarinas y medallones, también en el menú del juego.", "Swords, shields, bow, hookshot, hammer, boots, ocarinas and medallions, also in the game’s menu.",
     "6b13a9a398f0a.jpg"},
    {742439, 1956555, 28335926, "885c5b84d24f13469fc1eb44648a9c4eff97beb309872832314b8d72697e69e1", true, "Personajes 1998", "1998 Characters", "HugAMuffin",
     "Zelda, Sheik, Impa, Saria, Darunia, Ruto, la Gran Hada, Kaepora y Navi.", "Zelda, Sheik, Impa, Saria, Darunia, Ruto, the Great Fairy, Kaepora and Navi.",
     "6b29cb3e299fe.jpg"},
    {741660, 1933006, 5535457, "1c4eb9396bee12eef847ba8b6e1abdcdcc5da8e6888a9bf94b251167c107d6c4", true, "Enemigos 1998", "1998 Enemies", "HugAMuffin",
     "Lizalfos, Wolfos, ReDead, Gibdo, Skulltula, Peahat, Deku Baba y Gohma.", "Lizalfos, Wolfos, ReDead, Gibdo, Skulltula, Peahat, Deku Baba and Gohma.",
     "6b04c7b3ed032.jpg"},
    {750646, 1918251, 13475716, "54ffa49f725ade5f318bb678f49cdc353865d53d22e4d97fd3fd6ce53a4f2d51", true, "Túnicas lisas", "Plain Tunics", "LochNessHamster",
     "Las túnicas de un solo color, como tela, sin bordados. Con el Link N64 no se nota.", "Single-color cloth tunics without embroidery. Has no effect on the N64 Link.",
     "530-90_6b127e13a2e48.jpg"},
    {740191, 1889024, 1122626, "b06fd4a8e41003c51b10d6d0d38e952a79d17893ba58c9369e685d9e0c5cb229", true, "Espejo clásico", "Old Mirror Shield", "eblueapocalypse",
     "El escudo Espejo con la luna y la estrella del juego original.", "The Mirror Shield with the crescent moon and star from the original game.",
     "530-90_6af8661b5160f.jpg"},
    {751184, 1946093, 2896292, "0b73755b25d2012db9321d42d7dc32e8508215e8788bb6f4ca9bc569a1ddcea5", true, "Escudo del Héroe", "Hero's Shield", "ColonelBirdstrong",
     "El escudo de Majora’s Mask en lugar del escudo Deku.", "The shield from Majora’s Mask in place of the Deku Shield.",
     "6b13ad176b408.jpg"},
    {742864, 1897084, 47896, "6d92ae3de30be409c018a19c5b5b485ee122711806d02206498e22ac9317b72d", true, "Escudo de 3DS", "3DS Shield", "HugAMuffin",
     "El escudo Hyliano como era en Nintendo 3DS.", "The Hylian Shield as it was on Nintendo 3DS.",
     "530-90_6b00610713246.jpg"},
    {744835, 1904700, 1021182, "66dfed9027ef7a08783d070de9c3e7c967c3ac38c12111b277a7000b4dbaccd2", true, "Espada Deidad", "Fierce Deity Sword", "Lital",
     "La espada de la Fiera Deidad en lugar de la de Biggoron.", "The Fierce Deity’s sword in place of Biggoron’s.",
     "530-90_6b04b1e227fae.jpg"},
    {741053, 1891308, 1014547, "027406f2c154ffa97ad36dbbfc42ef81c78f3cad3b513aa5584694729401e601", true, "Malon clásica", "Classic Malon", "GeekyGami",
     "Malon adulta con el pelo suelto, como antes.", "Adult Malon with her hair down, as it used to be.",
     "530-90_6af9bc9bc2deb.jpg"},
};
// Este no se baja: sale de la copia del juego de cada quien (mods::kTrees), y solo se ofrece si los suyos están recortados.
inline const Offer kTreesOffer = {1, 0, 1258682, "", true, "Árboles completos", "Full Trees", "",
    "Al preparar el juego en la PC, los pinos y setos de cerca quedan en un triángulo. Aquí vuelven enteros. Hace falta la carpeta romfs de tu copia, en la PC.",
    "Preparing the game on a computer leaves nearby pines and hedges as a single triangle. This brings them back. It needs the romfs folder from your copy, on your computer.", ""};
