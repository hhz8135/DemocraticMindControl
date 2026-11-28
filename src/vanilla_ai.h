/* Vanilla build 25480438, editor-catalog-{terminids,automatons,illuminate}.json.
 * Every entry has an AiEnemyComponentData row. Keep sorted for binary lookup. */
static const struct { uint64_t resource; uint32_t faction; } vanilla_ai[] = {
    {UINT64_C(0x0002ba767df856f3), 0x08u}, /* Marauder - Conscript Tier 3 */
    {UINT64_C(0x089833d2880d9e06), 0x08u}, /* MG Raider - Entry 0034 */
    {UINT64_C(0x08e6ffc2474287bd), 0x04u}, /* Xenobite Ardent - Guy Staff Tier 2 */
    {UINT64_C(0x09dfb04b2e578bc3), 0x08u}, /* Trooper - Entry 0040 */
    {UINT64_C(0x09fe0be51a23396c), 0x08u}, /* Agitator - Elite Female */
    {UINT64_C(0x0ab7b92b131c228c), 0x02u}, /* Rupture Charger - Charger Burrower */
    {UINT64_C(0x0adc9f9173ad8e1d), 0x04u}, /* Voteless - Corrupted V2 */
    {UINT64_C(0x10081acef6163ef6), 0x02u}, /* Bile Warrior - Warrior Acid */
    {UINT64_C(0x137988cea16458f7), 0x08u}, /* Hulk Bruiser - Lieutenant Suppressor */
    {UINT64_C(0x1897bdd32105d2dc), 0x08u}, /* Hulk Scorcher - Lieutenant Ivory Legion Assault */
    {UINT64_C(0x1a7fcdff98c664b0), 0x02u}, /* Charger */
    {UINT64_C(0x1b5b9ac4f96b36e5), 0x08u}, /* Commissar - Entry 0121 */
    {UINT64_C(0x1e66ee1f6f7fd00e), 0x08u}, /* Hulk Obliterator - Lieutenant Artillery */
    {UINT64_C(0x1f0a91729c0004e0), 0x02u}, /* Spore Burst Hunter - Hunter Gloom */
    {UINT64_C(0x20b9c7734daead65), 0x04u}, /* Veracitor - Exomech Melee */
    {UINT64_C(0x215ce160a17be4cd), 0x08u}, /* Commissar - Conscript Commander Jump */
    {UINT64_C(0x257d805caa7e10c0), 0x08u}, /* Trooper - Conscript Shotgun */
    {UINT64_C(0x282eb766c1ffa6a1), 0x08u}, /* Gunship */
    {UINT64_C(0x2a12104f2853ae16), 0x08u}, /* Rocket Raider - Entry 0185 */
    {UINT64_C(0x30cf04b2ec8c9bd4), 0x08u}, /* Scout Raider - Conscript Scout */
    {UINT64_C(0x30f2dee2333f227a), 0x08u}, /* Factory Strider - Spawner Jammer */
    {UINT64_C(0x31bae74d2f064d8d), 0x08u}, /* Annihilator Tank - Tank Base */
    {UINT64_C(0x32541fc4ec7c9cdc), 0x02u}, /* Warrior - Warrior Tier 2 */
    {UINT64_C(0x32cdeada234fb8df), 0x08u}, /* Hulk Bruiser - Entry 0235 */
    {UINT64_C(0x36aa99cce5e60146), 0x02u}, /* Bile Spewer - Boomer */
    {UINT64_C(0x3aff5fd7d5450b99), 0x02u}, /* Charger Behemoth - Charger Bull */
    {UINT64_C(0x3d0e03e2d574e1ca), 0x02u}, /* Hunter - Hunter Tier 1 */
    {UINT64_C(0x3e0537d606438fea), 0x08u}, /* Hulk Scorcher - Lieutenant Assault */
    {UINT64_C(0x4019623142351cb6), 0x08u}, /* Trooper - Conscript Tier 1 */
    {UINT64_C(0x44458a2c52b002fb), 0x04u}, /* Voteless - Corrupted V3 */
    {UINT64_C(0x453fe22c634eb30f), 0x04u}, /* Gatekeeper - Exomech Ranged */
    {UINT64_C(0x4e97fb073bdc7a4b), 0x02u}, /* Warrior - Warrior Tier 1 Captive */
    {UINT64_C(0x51eea86bf6997e4e), 0x02u}, /* Scavenger - Scavenger Tier 1 */
    {UINT64_C(0x52018deb9ab6827e), 0x08u}, /* Trooper - Entry 0396 */
    {UINT64_C(0x53d8919d7b8abd67), 0x08u}, /* Annihilator Tank - Tank Heavycannon */
    {UINT64_C(0x54e107dacf6929cb), 0x08u}, /* Berserker - Berserker Iron Fleet */
    {UINT64_C(0x57eed0eac346cd9d), 0x08u}, /* Devastator - Soldier Ivory Legion */
    {UINT64_C(0x58b2b86c11369241), 0x08u}, /* Incendiary MG Devastator - Soldier MG Ivory Legion */
    {UINT64_C(0x5ca832447445c0ba), 0x02u}, /* Hunter - Hunter Tier 2 */
    {UINT64_C(0x6021e22338333d88), 0x02u}, /* Nursing Spewer - Boomer Nurser Mission */
    {UINT64_C(0x604a794ec45bb820), 0x04u}, /* Elevated Overseer - Jet Champion */
    {UINT64_C(0x63df3d07b7424588), 0x08u}, /* Barrager Tank - Tank Rocketlauncher */
    {UINT64_C(0x64090088502435dd), 0x02u}, /* Shrieker */
    {UINT64_C(0x64ba5f030b114ec1), 0x08u}, /* Raider - Conscript Tier 2 */
    {UINT64_C(0x67dc32dca4f02d33), 0x04u}, /* Fleshmob - Meatglue */
    {UINT64_C(0x6b202392f4ab605e), 0x02u}, /* Spore Charger - Charger Acid */
    {UINT64_C(0x6dab2eadf5d8b692), 0x08u}, /* Hulk Firebomber - Lieutenant Ivory Legion */
    {UINT64_C(0x728421351d440ebc), 0x02u}, /* Spore Burst Warrior - Warrior Gloom */
    {UINT64_C(0x72a83e49ced6db3d), 0x02u}, /* Bile Spitter - Scavenger Spitter */
    {UINT64_C(0x746a7f3beda32699), 0x08u}, /* Radical - Elite Rusher */
    {UINT64_C(0x78e1497571012c47), 0x04u}, /* Voteless - Corrupted */
    {UINT64_C(0x7b48cacdbacb3881), 0x08u}, /* Trooper - Conscript Elite */
    {UINT64_C(0x7ece5304f868f6b3), 0x08u}, /* Trooper - Conscript Base */
    {UINT64_C(0x82a87ad8d595b2ba), 0x08u}, /* Pyro Trooper - Conscript Flamer */
    {UINT64_C(0x856e9710e45e760f), 0x08u}, /* Assault Raider - Conscript Jump Melee */
    {UINT64_C(0x883401af2a98a5f6), 0x02u}, /* Predator Hunter - Hunter Tier 3 */
    {UINT64_C(0x8ff0a839830a7692), 0x02u}, /* Scavenger - Scavenger Base */
    {UINT64_C(0x905809a4c28d8a45), 0x04u}, /* Crusher - Bodyhorror Helmetguy */
    {UINT64_C(0x9076eeed17fcee35), 0x08u}, /* Reinforced Scout Strider - Entry 0654 */
    {UINT64_C(0x91ebd77931110afc), 0x08u}, /* Devastator - Entry 0658 */
    {UINT64_C(0x960b48a421a3faaa), 0x02u}, /* Dragonroach - Dragon */
    {UINT64_C(0x9647b00cc3a9d36f), 0x08u}, /* Rocket Devastator - Soldier RPG */
    {UINT64_C(0x965eae5a51acdd4a), 0x04u}, /* Harvester - Tripod */
    {UINT64_C(0x96ba14c9ebb49ce1), 0x08u}, /* Hulk - Lieutenant Base */
    {UINT64_C(0x9a8a3aae287b230c), 0x02u}, /* Scavenger - Scavenger Tier 2 */
    {UINT64_C(0x9d8827fed763650e), 0x08u}, /* Agitator - Elite */
    {UINT64_C(0x9e2e17f2ccccafdd), 0x02u}, /* Bile Titan - Strider */
    {UINT64_C(0x9f57782f00e6ed20), 0x08u}, /* Trooper - Conscript Ivory Legion */
    {UINT64_C(0xa05bd1ec67b3ac4c), 0x02u}, /* Charger Behemoth - Charger Tier2 */
    {UINT64_C(0xa1f37bf2a40fbde4), 0x02u}, /* Hive Guard - Warrior Plus */
    {UINT64_C(0xa35207c6f2150806), 0x02u}, /* Rupture Warrior - Warrior Burrower */
    {UINT64_C(0xa381a11c07d3eb94), 0x02u}, /* Rupture Spewer - Boomer Burrower */
    {UINT64_C(0xa4552f97033392f4), 0x08u}, /* MG Raider - Entry 0747 */
    {UINT64_C(0xa6a68d8af177f3a1), 0x08u}, /* Berserker */
    {UINT64_C(0xa71aafd82c6ebc92), 0x08u}, /* Commissar - Conscript Commander */
    {UINT64_C(0xaab438596f5e8fd9), 0x02u}, /* Pouncer - Scavenger Predator */
    {UINT64_C(0xac60e78435098c9d), 0x04u}, /* Watcher - Observer */
    {UINT64_C(0xae57fcdb49f74e98), 0x08u}, /* Trooper - Entry 0790 */
    {UINT64_C(0xae63e525853d7044), 0x08u}, /* Devastator - Soldier */
    {UINT64_C(0xaf0f9b3a163787a5), 0x08u}, /* Trooper - Conscript Jump */
    {UINT64_C(0xb056f8fc74aba02d), 0x08u}, /* Trooper - Entry 0806 */
    {UINT64_C(0xb2a6fa1e4284c7e6), 0x02u}, /* Warrior - Warrior Tier 2 Guard */
    {UINT64_C(0xb4ed319b39f5457b), 0x08u}, /* MG Raider - Entry 0831 */
    {UINT64_C(0xb5dbc0c240c921ad), 0x08u}, /* Berserker - Berserker Ivory Legion */
    {UINT64_C(0xb92435fbf60f0748), 0x08u}, /* Heavy Devastator - Soldier MG */
    {UINT64_C(0xbc242702fb46b7e7), 0x08u}, /* Vox Engine - Siege Engine */
    {UINT64_C(0xbe39e313a1e46bb9), 0x02u}, /* Warrior - Warrior Tier 1 */
    {UINT64_C(0xbe743b2faa3a6e26), 0x08u}, /* Devastator - Soldier Jumppack */
    {UINT64_C(0xc626d2bb495a202d), 0x08u}, /* Devastator - Soldier Iron Fleet */
    {UINT64_C(0xc6449ffd9ea3779c), 0x08u}, /* Shredder Tank - Tank Autocannons */
    {UINT64_C(0xc9bcccb0a54a82a4), 0x08u}, /* Rocket Devastator - Soldier RPG Ivory Legion */
    {UINT64_C(0xcbb1ba3366009c3a), 0x08u}, /* Radical - Elite Rusher Female */
    {UINT64_C(0xcc188f0c80505c6c), 0x04u}, /* Wretch - Bodyhorror Bladed */
    {UINT64_C(0xcc7022fdd172089b), 0x02u}, /* Nursing Spewer - Boomer Nurser */
    {UINT64_C(0xccae5264acd591b7), 0x02u}, /* Bile Spewer - Boomer Tier 2 */
    {UINT64_C(0xd1e990baf22d5a52), 0x02u}, /* Predator Stalker - Entry 0957 */
    {UINT64_C(0xd37e8d120d2836e3), 0x08u}, /* Factory Strider - Spawner */
    {UINT64_C(0xd522fd4748d443a5), 0x02u}, /* Brood Commander - Warrior Big */
    {UINT64_C(0xd5792f6856b06ba4), 0x08u}, /* Berserker - Berserker Jumppack */
    {UINT64_C(0xd63fcbff0851b7af), 0x04u}, /* Harvester - Tripod Tier 2 */
    {UINT64_C(0xd8cbc4a807a6d035), 0x08u}, /* Brawler - Conscript Melee */
    {UINT64_C(0xd9511e9f6bd62e3f), 0x02u}, /* Hunter - Hunter Base */
    {UINT64_C(0xda40bb347c7447f2), 0x04u}, /* Overseer - Guy Staff */
    {UINT64_C(0xdb964631be1cf501), 0x02u}, /* Spore Burst Scavenger - Scavenger Gloom */
    {UINT64_C(0xdcf8e74212fbee3b), 0x02u}, /* Impaler */
    {UINT64_C(0xdfbacbd977a948dc), 0x02u}, /* Scavenger - Scavenger Tier 1 Captive */
    {UINT64_C(0xe0353177f1329573), 0x08u}, /* Conflagration Devastator - Soldier Shotgun Ivory Legion */
    {UINT64_C(0xe44ec9f9b3fe1d2a), 0x08u}, /* Hulk Scorcher - Entry 1059 */
    {UINT64_C(0xe683d2ca5618d74a), 0x08u}, /* Raider - Conscript Ivory Legion Tier 2 */
    {UINT64_C(0xe8f19a0aa958e46d), 0x04u}, /* Crescent Overseer - Beamer Champion */
    {UINT64_C(0xeacee39fa017b495), 0x02u}, /* Warrior - Warrior Base */
    {UINT64_C(0xef04cb84d097a497), 0x02u}, /* Spore Burst Bile Titan - Strider Gloom */
    {UINT64_C(0xef570293245a17c2), 0x08u}, /* War Strider - Assault Walker */
    {UINT64_C(0xf0b26fa9258128d3), 0x02u}, /* Shrieker - Shrieker Gloom */
    {UINT64_C(0xf1610ac48cdc5240), 0x04u}, /* Overseer - Guy Staff Fake */
    {UINT64_C(0xf540ca9d9d4a422e), 0x02u}, /* Stalker */
    {UINT64_C(0xf66d0bad8693779a), 0x08u}, /* Rocket Devastator - Soldier RPG Assassinate */
    {UINT64_C(0xf79cd8bb654397df), 0x02u}, /* Alpha Commander - Warrior Big Tier2 */
    {UINT64_C(0xf8131632aa867107), 0x08u}, /* Scout Strider - Walker Scout */
    {UINT64_C(0xf8b5a81a86d5d4eb), 0x08u}, /* Heavy Devastator - Soldier MG Assassinate */
    {UINT64_C(0xfb9937035d652c43), 0x08u}, /* Trooper - Conscript Scout Walker Rider */
    {UINT64_C(0xfc8dec78be8ab47d), 0x08u}, /* Devastator - Entry 1166 */
    {UINT64_C(0xfd5247653c897803), 0x02u}, /* Charger Behemoth - Entry 1169 */
};
