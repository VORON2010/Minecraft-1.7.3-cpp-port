#include <utility>
#include "world/level/tile/Tile.h"
#include "world/item/Item.h"
#include "world/item/enchantment/Enchantment.h"
#include "world/level/tile/FurnaceTile.h"
#include "world/level/tile/SlabTile.h"
#include "world/level/tile/TNTTile.h"

#include <stdexcept>

#include "world/level/Level.h"
#include "world/level/LevelSource.h"
#include "world/entity/Entity.h"
#include "world/entity/item/EntityItem.h"
#include "world/entity/player/Player.h"
#include "world/item/ItemInstance.h"
#include "world/stats/StatList.h"


std::array<Tile *, 256> Tile::tiles;

std::array<bool, 256> Tile::shouldTick = {};
std::array<bool, 256> Tile::solid = {};
std::array<bool, 256> Tile::isEntityTile = {};
std::array<int_t, 256> Tile::lightBlock = {};
std::array<bool, 256> Tile::translucent = {};
std::array<int_t, 256> Tile::lightEmission = {};
std::array<bool, 256> Tile::notifyRenderOnDataChange = {};


StepSound Tile::soundPowderFootstep(u"stone", 1.0f, 1.0f);
StepSound Tile::soundWoodFootstep(u"wood", 1.0f, 1.0f);
StepSound Tile::soundGravelFootstep(u"gravel", 1.0f, 1.0f);
StepSound Tile::soundGrassFootstep(u"grass", 1.0f, 1.0f);
StepSound Tile::soundStoneFootstep(u"stone", 1.0f, 1.0f);
StepSound Tile::soundMetalFootstep(u"stone", 1.0f, 1.5f);
StepSoundGlass Tile::soundGlassFootstep(u"stone", 1.0f, 1.0f);
StepSound Tile::soundClothFootstep(u"cloth", 1.0f, 1.0f);
StepSound Tile::soundSandFootstep(u"sand", 1.0f, 1.0f);
StepSound Tile::soundSnowFootstep(u"snow", 1.0f, 1.0f);
StepSoundLadder Tile::soundLadderFootstep(u"ladder", 1.0f, 1.0f);
StepSoundAnvil Tile::soundAnvilFootstep(u"anvil", 0.3f, 1.0f);


#include "world/level/tile/StoneTile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/WoodTile.h"
#include "world/level/tile/SandTile.h"
#include "world/level/tile/SandStoneTile.h"
#include "world/level/tile/GravelTile.h"
#include "world/level/tile/TreeTile.h"
#include "world/level/tile/LeafTile.h"
#include "world/level/tile/FlowerTile.h"
#include "world/level/tile/CropsTile.h"
#include "world/level/tile/FarmlandTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/DeadBushTile.h"
#include "world/level/tile/MushroomTile.h"
#include "world/level/tile/ReedTile.h"
#include "world/level/tile/CactusTile.h"
#include "world/level/tile/PumpkinTile.h"
#include "world/level/tile/SnowTile.h"
#include "world/level/tile/IceTile.h"
#include "world/level/tile/BedTile.h"
#include "world/level/tile/WorkbenchTile.h"
#include "world/level/tile/TransparentTile.h"
#include "world/level/tile/LiquidTile.h"
#include "world/level/material/LiquidMaterial.h"
#include "world/level/tile/OreTile.h"
#include "world/level/tile/RedstoneOreTile.h"
#include "world/level/tile/TorchTile.h"
#include "world/level/tile/FireTile.h"
#include "world/level/tile/SaplingTile.h"
#include "world/level/tile/SpongeTile.h"
#include "world/level/tile/GlassTile.h"
#include "world/level/tile/WebTile.h"
#include "world/level/tile/ClothTile.h"
#include "world/level/tile/ColoredTiles.h"
#include "world/level/tile/ClayTile.h"
#include "world/level/tile/BookshelfTile.h"
#include "world/level/tile/SnowBlockTile.h"
#include "world/level/tile/FenceTile.h"
#include "world/level/tile/SoulSandTile.h"
#include "world/level/tile/GlowStoneTile.h"
#include "world/level/tile/PortalTile.h"
#include "world/level/tile/StairTile.h"
#include "world/level/tile/LadderTile.h"
#include "world/level/tile/TrapDoorTile.h"
#include "world/level/tile/DoorTile.h"
#include "world/level/tile/NoteTile.h"
#include "world/level/tile/JukeboxTile.h"
#include "world/level/tile/DispenserTile.h"
#include "world/level/tile/SignTile.h"
#include "world/level/tile/RedStoneDustTile.h"
#include "world/level/tile/NotGateTile.h"
#include "world/level/tile/LeverTile.h"
#include "world/level/tile/ButtonTile.h"
#include "world/level/tile/PressurePlateTile.h"
#include "world/level/tile/RepeaterTile.h"
#include "world/level/tile/RailTile.h"
#include "world/level/tile/DetectorRailTile.h"
#include "world/level/tile/ChestTile.h"
#include "world/level/tile/LockedChestTile.h"
#include "world/level/tile/PistonBaseTile.h"
#include "world/level/tile/PistonExtensionTile.h"
#include "world/level/tile/PistonMovingTile.h"
#include "world/level/tile/MobSpawnerTile.h"
#include "world/level/tile/CakeTile.h"
#include "world/level/tile/RedstoneLampTile.h"
#include "world/level/tile/EnderChestTile.h"
#include "world/level/tile/SkullTile.h"
#include "world/level/tile/BeaconTile.h"
#include "world/level/tile/CocoaTile.h"
#include "world/level/tile/WallTile.h"
#include "world/level/tile/FlowerPotTile.h"
#include "world/level/tile/CropsTile.h"
#include "world/level/tile/OreTile.h"
#include "world/entity/item/ExperienceOrb.h"
#include "world/level/tile/StoneBrickTile.h"
#include "world/level/tile/EndPortalFrameTile.h"
#include "world/level/tile/EndPortalTile.h"
#include "world/level/tile/DragonEggTile.h"
#include "world/level/tile/BrewingStandTile.h"
#include "world/level/tile/EnchantmentTableTile.h"
#include "world/level/tile/AnvilTile.h"
#include "world/level/material/DecorationMaterial.h"
#include "world/level/tile/NetherWartTile.h"
#include "world/level/tile/InfestedTile.h"
#include "world/level/tile/HugeMushroomTile.h"
#include "world/level/tile/PaneTile.h"
#include "world/level/tile/MelonTile.h"
#include "world/level/tile/StemTile.h"
#include "world/level/tile/VineTile.h"
#include "world/level/tile/FenceGateTile.h"
#include "world/level/tile/MyceliumTile.h"
#include "world/level/tile/WaterlilyTile.h"
StoneTile Tile::rock = StoneTile(1, 1);
GrassTile Tile::grass = GrassTile(2);
DirtTile Tile::dirt = DirtTile(3, 2);
WoodTile Tile::wood = WoodTile(5, 4);

SandTile Tile::sand = SandTile(12, 18);
GravelTile Tile::gravel = GravelTile(13, 19);

TreeTile Tile::treeTrunk = TreeTile(17);
LeafTile Tile::leaves = LeafTile(18, 52);
TallGrassTile Tile::tallGrass = TallGrassTile(31, 39);
DeadBushTile Tile::deadBush = DeadBushTile(32, 55);
FlowerTile Tile::flower = FlowerTile(37, 13);
FlowerTile Tile::rose = FlowerTile(38, 12);
MushroomTile Tile::brownMushroom = MushroomTile(39, 29);
MushroomTile Tile::redMushroom = MushroomTile(40, 28);

Tile Tile::cobblestone = Tile(4, 16, Material::stone);
Tile Tile::bedrock = Tile(7, 17, Material::stone);
static LiquidTileDynamic waterTile(8, 205, Material::water);
LiquidTile &Tile::water = waterTile;
static LiquidTileStatic calmWaterTile(9, 205, Material::water);
LiquidTile &Tile::calmWater = calmWaterTile;
static LiquidTileDynamic lavaTile(10, 237, Material::lava);
LiquidTile &Tile::lava = lavaTile;
static LiquidTileStatic calmLavaTile(11, 237, Material::lava);
LiquidTile &Tile::calmLava = calmLavaTile;
Tile Tile::goldOre = Tile(14, 32, Material::stone);
Tile Tile::ironOre = Tile(15, 33, Material::stone);
OreTile Tile::coalOre = OreTile(16, 34);
OreTile Tile::lapisOre = OreTile(21, 160);
static SandStoneTile sandstoneTile(24, 192);
Tile &Tile::sandstone = sandstoneTile;
DispenserTile Tile::dispenser = DispenserTile(23, 45, Material::stone);
NoteTile Tile::noteBlock = NoteTile(25, 74, Material::wood);
BedTile Tile::bed = BedTile(26, 134);
RailTile Tile::railPowered = RailTile(27, 179, true);
DetectorRailTile Tile::railDetector = DetectorRailTile(28, 195);
SlabTile Tile::slabDouble = SlabTile(43, true);
SlabTile Tile::slabSingle = SlabTile(44, false);
Tile Tile::mossyCobblestone = Tile(48, 36, Material::stone);
Tile Tile::obsidian = Tile(49, 37, Material::stone);
OreTile Tile::diamondOre = OreTile(56, 50);
WorkbenchTile Tile::workBench = WorkbenchTile(58);
CropsTile Tile::crops = CropsTile(59, 88);
FarmlandTile Tile::farmland = FarmlandTile(60);
FurnaceTile Tile::furnace = FurnaceTile(61, false);
FurnaceTile Tile::furnaceLit = FurnaceTile(62, true);
RailTile Tile::rail = RailTile(66, 128, false);
RedstoneOreTile Tile::redstoneOre = RedstoneOreTile(73, 51, false);
RedstoneOreTile Tile::redstoneOreGlowing = RedstoneOreTile(74, 51, true);
SnowTile Tile::snow = SnowTile(78, 66);
IceTile Tile::ice = IceTile(79, 67);
CactusTile Tile::cactus = CactusTile(81, 70);
static ClayTile clayTile(82, 72);
Tile &Tile::clay = clayTile;
ReedTile Tile::reed = ReedTile(83, 73);
JukeboxTile Tile::jukebox = JukeboxTile(84, 74, Material::wood);
PumpkinTile Tile::pumpkin = PumpkinTile(86, 102, false);
TorchTile Tile::torch = TorchTile(50, 80);
FireTile Tile::fire = FireTile(51, 31);
SaplingTile Tile::sapling = SaplingTile(6, 15);

SpongeTile Tile::sponge = SpongeTile(19, 48, Material::sponge);
GlassTile Tile::glass = GlassTile(20, 49, Material::glass, false);
Tile Tile::lapisBlock = Tile(22, 144, Material::stone);
WebTile Tile::cobweb = WebTile(30, 11, Material::web);
ClothTile Tile::wool = ClothTile(35, 64, Material::cloth);
Tile Tile::goldBlock = Tile(41, 23, Material::iron);
Tile Tile::ironBlock = Tile(42, 22, Material::iron);
Tile Tile::brick = Tile(45, 7, Material::stone);
BookshelfTile Tile::bookshelf = BookshelfTile(47, 35, Material::wood);
Tile Tile::diamondBlock = Tile(57, 24, Material::iron);
SnowBlockTile Tile::snowBlock = SnowBlockTile(80, 66, Material::builtSnow);
FenceTile Tile::fence = FenceTile(85, 4, Material::wood);
Tile Tile::netherrack = Tile(87, 103, Material::stone);
SoulSandTile Tile::soulSand = SoulSandTile(88, 104, Material::sand);
GlowStoneTile Tile::glowstone = GlowStoneTile(89, 105, Material::stone);
PortalTile Tile::portal = PortalTile(90, 14);
PumpkinTile Tile::jackOLantern = PumpkinTile(91, 102, true);
TNTTile Tile::tnt = TNTTile(46, 8);
MobSpawnerTile Tile::mobSpawner = MobSpawnerTile(52, 65);
CakeTile Tile::cake = CakeTile(92, 121);
RepeaterTile Tile::repeaterIdle = RepeaterTile(93, false);
RepeaterTile Tile::repeaterActive = RepeaterTile(94, true);
LockedChestTile Tile::lockedChest = LockedChestTile(95);
PistonBaseTile Tile::pistonStickyBase = PistonBaseTile(29, 106, true);
PistonBaseTile Tile::pistonBase = PistonBaseTile(33, 107, false);
PistonExtensionTile Tile::pistonExtension = PistonExtensionTile(34, 107);
PistonMovingTile Tile::pistonMoving = PistonMovingTile(36);

DoorTile Tile::doorWood = DoorTile(64, 97, Material::wood, false);
LadderTile Tile::ladder = LadderTile(65, 83);
StairTile Tile::stairsWood = StairTile(53, Tile::wood);
StairTile Tile::stairsStone = StairTile(67, Tile::cobblestone);
ChestTile Tile::chest = ChestTile(54);
TrapDoorTile Tile::trapdoor = TrapDoorTile(96, 84, Material::wood);
DoorTile Tile::doorIron = DoorTile(71, 98, Material::iron, true);
SignTile Tile::signPost = SignTile(63, true);
SignTile Tile::signWall = SignTile(68, false);

RedStoneDustTile Tile::redstoneWire = RedStoneDustTile(55, 164);
LeverTile Tile::lever = LeverTile(69, 96);
PressurePlateTile Tile::pressurePlateStone = PressurePlateTile(70, 1, PressurePlateTile::Sensitivity::MOBS, Material::stone);
PressurePlateTile Tile::pressurePlateWood = PressurePlateTile(72, 4, PressurePlateTile::Sensitivity::EVERYTHING, Material::wood);
NotGateTile Tile::torchRedstoneIdle = NotGateTile(75, 115, false);
NotGateTile Tile::torchRedstoneActive = NotGateTile(76, 99, true);
ButtonTile Tile::buttonStone = ButtonTile(77, 1);

// b1.8
InfestedTile Tile::monsterEgg = InfestedTile(97);
StoneBrickTile Tile::stoneBrick = StoneBrickTile(98);
HugeMushroomTile Tile::hugeMushroomBrown = HugeMushroomTile(99, 142, 0);
HugeMushroomTile Tile::hugeMushroomRed = HugeMushroomTile(100, 142, 1);
PaneTile Tile::ironBars = PaneTile(101, 85, 85, Material::iron);
PaneTile Tile::glassPane = PaneTile(102, 49, 148, Material::glass);
MelonTile Tile::melon = MelonTile(103);
StemTile Tile::pumpkinStem = StemTile(104, Tile::pumpkin);
StemTile Tile::melonStem = StemTile(105, Tile::melon);
VineTile Tile::vine = VineTile(106);
FenceGateTile Tile::fenceGate = FenceGateTile(107, 4);
StairTile Tile::stairsBrick = StairTile(108, Tile::brick);
StairTile Tile::stairsStoneBrick = StairTile(109, Tile::stoneBrick);

// 1.0
MyceliumTile Tile::mycelium = MyceliumTile(110);
WaterlilyTile Tile::waterlily = WaterlilyTile(111, 76);
Tile Tile::netherBrick = Tile(112, 224, Material::stone);
FenceTile Tile::netherFence = FenceTile(113, 224, Material::stone);
StairTile Tile::stairsNetherBrick = StairTile(114, Tile::netherBrick);
NetherWartTile Tile::netherWart = NetherWartTile(115);
EndPortalTile Tile::endPortal = EndPortalTile(119, Material::portal);
EndPortalFrameTile Tile::endPortalFrame = EndPortalFrameTile(120);
Tile Tile::endStone = Tile(121, 175, Material::stone);
DragonEggTile Tile::dragonEgg = DragonEggTile(122, 167);
BrewingStandTile Tile::brewingStand = BrewingStandTile(117);
EnchantmentTableTile Tile::enchantTable = EnchantmentTableTile(116);
AnvilTile Tile::anvil = AnvilTile(145);
StainedGlassTile Tile::stainedGlass = StainedGlassTile(241, 180);
ConcreteTile Tile::concrete = ConcreteTile(251, 181);
ConcretePowderTile Tile::concretePowder = ConcretePowderTile(252, 19);
CauldronTile Tile::cauldron = CauldronTile(118);

// 1.5.2: blocks 1.2-1.4.7, sprite numbers from 1.4.7
RedstoneLampTile Tile::redstoneLamp = RedstoneLampTile(123, false);
RedstoneLampTile Tile::redstoneLampLit = RedstoneLampTile(124, true);
WoodSlabTile Tile::woodSlabDouble = WoodSlabTile(125, true);
WoodSlabTile Tile::woodSlab = WoodSlabTile(126, false);
CocoaTile Tile::cocoa = CocoaTile(127);
StairTile Tile::stairsSandstone = StairTile(128, Tile::sandstone);
OreTile Tile::emeraldOre = OreTile(129, 171);
EnderChestTile Tile::enderChest = EnderChestTile(130);
SkullTile Tile::skull = SkullTile(144);
BeaconTile Tile::beacon = BeaconTile(138);
Tile Tile::emeraldBlock = Tile(133, 25, Material::iron);
StairTile Tile::stairsSpruce = StairTile(134, Tile::wood, 1);
StairTile Tile::stairsBirch = StairTile(135, Tile::wood, 2);
StairTile Tile::stairsJungle = StairTile(136, Tile::wood, 3);
WallTile Tile::cobbleWall = WallTile(139, Tile::cobblestone);
FlowerPotTile Tile::flowerPot = FlowerPotTile(140);
CarrotTile Tile::carrots = CarrotTile(141);
PotatoTile Tile::potatoes = PotatoTile(142);
ButtonTile Tile::buttonWood = ButtonTile(143, 4, true);

void Tile::initTiles152()
{
	redstoneLamp.setDestroyTime(0.3f).setSoundType(soundGlassFootstep);
	redstoneLampLit.setDestroyTime(0.3f).setSoundType(soundGlassFootstep).setLightEmission(15);
	woodSlabDouble.setDestroyTime(2.0f).setExplodeable(5.0f).setSoundType(soundWoodFootstep);
	woodSlab.setDestroyTime(2.0f).setExplodeable(5.0f).setSoundType(soundWoodFootstep);
	cocoa.setDestroyTime(0.2f).setExplodeable(5.0f).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	stairsSandstone.setDestroyTime(0.8f).setLightBlock(255).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();
	emeraldOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	skull.setDestroyTime(1.0f).setSoundType(soundStoneFootstep);
	beacon.setDestroyTime(3.0f).setLightEmission(15).setSoundType(soundStoneFootstep);
	enderChest.setDestroyTime(22.5f).setExplodeable(1000.0f).setSoundType(soundStoneFootstep).setLightEmission(7);
	emeraldBlock.setDestroyTime(5.0f).setExplodeable(10.0f).setSoundType(soundMetalFootstep);
	stairsSpruce.setDestroyTime(2.0f).setExplodeable(5.0f).setLightBlock(255).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	stairsBirch.setDestroyTime(2.0f).setExplodeable(5.0f).setLightBlock(255).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	stairsJungle.setDestroyTime(2.0f).setExplodeable(5.0f).setLightBlock(255).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	cobbleWall.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();
	flowerPot.setDestroyTime(0.0f).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();
	carrots.setDestroyTime(0.0f).setSoundType(soundGrassFootstep).setNotifyRenderOnDataChange();
	potatoes.setDestroyTime(0.0f).setSoundType(soundGrassFootstep).setNotifyRenderOnDataChange();
	buttonWood.setDestroyTime(0.5f).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();

	redstoneLamp.setDescriptionId(u"tile.redstoneLight");
	redstoneLampLit.setDescriptionId(u"tile.redstoneLight");
	woodSlabDouble.setDescriptionId(u"tile.woodSlab");
	woodSlab.setDescriptionId(u"tile.woodSlab");
	cocoa.setDescriptionId(u"tile.cocoa");
	stairsSandstone.setDescriptionId(u"tile.stairsSandStone");
	emeraldOre.setDescriptionId(u"tile.oreEmerald");
	enderChest.setDescriptionId(u"tile.enderChest");
	skull.setDescriptionId(u"tile.skull");
	beacon.setDescriptionId(u"tile.beacon");
	emeraldBlock.setDescriptionId(u"tile.blockEmerald");
	stairsSpruce.setDescriptionId(u"tile.stairsWoodSpruce");
	stairsBirch.setDescriptionId(u"tile.stairsWoodBirch");
	stairsJungle.setDescriptionId(u"tile.stairsWoodJungle");
	cobbleWall.setDescriptionId(u"tile.cobbleWall");
	flowerPot.setDescriptionId(u"tile.flowerPot");
	carrots.setDescriptionId(u"tile.carrots");
	potatoes.setDescriptionId(u"tile.potatoes");
	buttonWood.setDescriptionId(u"tile.button");

	// sapling, crops and logs keep the variant in data
	treeTrunk.setNotifyRenderOnDataChange();
	slabSingle.setNotifyRenderOnDataChange();
	slabDouble.setNotifyRenderOnDataChange();
}
void Tile::initTiles()
{
	rock.setDestroyTime(1.5f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	grass.setDestroyTime(0.6f).setSoundType(soundGrassFootstep);
	dirt.setDestroyTime(0.5f).setSoundType(soundGravelFootstep);
	wood.setDestroyTime(2.0f).setExplodeable(5.0f).setSoundType(soundWoodFootstep);

	sand.setDestroyTime(0.5f).setSoundType(soundSandFootstep);
	gravel.setDestroyTime(0.6f).setSoundType(soundGravelFootstep);

	treeTrunk.setDestroyTime(2.0f).setSoundType(soundWoodFootstep);
	leaves.setDestroyTime(0.2f).setLightBlock(1).setSoundType(soundGrassFootstep);
	tallGrass.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	deadBush.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	flower.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	rose.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	brownMushroom.setDestroyTime(0.0f).setLightEmission(1).setSoundType(soundGrassFootstep);
	redMushroom.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	bedrock.setDestroyTime(-1.0f).setExplodeable(6000000.0f).setSoundType(soundStoneFootstep);

	water.setDestroyTime(100.0f);
	calmWater.setDestroyTime(100.0f);
	lava.setDestroyTime(0.0f);
	calmLava.setDestroyTime(100.0f);
	reed.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	pumpkin.setDestroyTime(1.0f).setSoundType(soundWoodFootstep);
	cactus.setDestroyTime(0.4f).setSoundType(soundClothFootstep);

	cobblestone.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	sandstone.setDestroyTime(0.8f).setSoundType(soundStoneFootstep);
	noteBlock.setDestroyTime(0.8f);
	bed.setDestroyTime(0.2f).setSoundType(soundStoneFootstep);
	slabDouble.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	slabSingle.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	mossyCobblestone.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	dispenser.setDestroyTime(3.5f).setSoundType(soundStoneFootstep);
	obsidian.setDestroyTime(10.0f).setExplodeable(2000.0f).setSoundType(soundStoneFootstep);
	workBench.setDestroyTime(2.5f).setSoundType(soundWoodFootstep);
	crops.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	farmland.setDestroyTime(0.6f).setSoundType(soundGravelFootstep);
	furnace.setDestroyTime(3.5f).setSoundType(soundStoneFootstep);
	furnaceLit.setDestroyTime(3.5f).setSoundType(soundStoneFootstep).setLightEmission(13);

	goldOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	ironOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	coalOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	lapisOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	diamondOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	jukebox.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	redstoneOre.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	redstoneOreGlowing.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	snow.setDestroyTime(0.1f).setSoundType(soundClothFootstep);
	ice.setDestroyTime(0.5f).setLightBlock(3).setSoundType(soundGlassFootstep);
	torch.setDestroyTime(0.0f).setLightEmission(14).setSoundType(soundWoodFootstep);
	fire.setDestroyTime(0.0f).setLightEmission(15).setSoundType(soundWoodFootstep);
	sapling.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	clay.setDestroyTime(0.6f).setSoundType(soundGravelFootstep);

	sponge.setDestroyTime(0.6f).setSoundType(soundGrassFootstep);
	glass.setDestroyTime(0.3f).setSoundType(soundGlassFootstep);
	stainedGlass.setDestroyTime(0.3f).setSoundType(soundGlassFootstep);
	concrete.setDestroyTime(1.8f).setSoundType(soundStoneFootstep);
	concretePowder.setDestroyTime(0.5f).setSoundType(soundSandFootstep);
	lapisBlock.setDestroyTime(3.0f).setExplodeable(5.0f).setSoundType(soundStoneFootstep);
	cobweb.setDestroyTime(4.0f).setLightBlock(1).setSoundType(soundPowderFootstep);
	wool.setDestroyTime(0.8f).setSoundType(soundClothFootstep);
	goldBlock.setDestroyTime(3.0f).setExplodeable(10.0f).setSoundType(soundMetalFootstep);
	ironBlock.setDestroyTime(5.0f).setExplodeable(10.0f).setSoundType(soundMetalFootstep);
	brick.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	bookshelf.setDestroyTime(1.5f).setSoundType(soundWoodFootstep);
	diamondBlock.setDestroyTime(5.0f).setExplodeable(10.0f).setSoundType(soundMetalFootstep);
	snowBlock.setDestroyTime(0.2f).setSoundType(soundClothFootstep);
	fence.setDestroyTime(2.0f).setExplodeable(5.0f).setSoundType(soundWoodFootstep);
	netherrack.setDestroyTime(0.4f).setSoundType(soundStoneFootstep);
	soulSand.setDestroyTime(0.5f).setSoundType(soundSandFootstep);
	glowstone.setDestroyTime(0.3f).setSoundType(soundGlassFootstep).setLightEmission(15);
	portal.setDestroyTime(-1.0f).setLightEmission(11).setSoundType(soundGlassFootstep);
	jackOLantern.setDestroyTime(1.0f).setSoundType(soundWoodFootstep).setLightEmission(15);
	tnt.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	mobSpawner.setDestroyTime(5.0f).setSoundType(soundMetalFootstep);
	cake.setDestroyTime(0.5f).setSoundType(soundClothFootstep);
	repeaterIdle.setDestroyTime(0.0f).setSoundType(soundWoodFootstep);
	repeaterActive.setDestroyTime(0.0f).setLightEmission(9).setSoundType(soundWoodFootstep);
	pistonStickyBase.setDestroyTime(0.5f).setSoundType(soundStoneFootstep);
	pistonBase.setDestroyTime(0.5f).setSoundType(soundStoneFootstep);
	pistonExtension.setDestroyTime(0.5f).setSoundType(soundStoneFootstep);
	pistonMoving.setDestroyTime(-1.0f);

	doorWood.setDestroyTime(3.0f).setSoundType(soundWoodFootstep);
	ladder.setDestroyTime(0.4f).setSoundType(soundWoodFootstep);
	stairsWood.setDestroyTime(2.0f).setExplodeable(5.0f).setLightBlock(255).setSoundType(soundWoodFootstep);
	stairsStone.setDestroyTime(2.0f).setExplodeable(10.0f).setLightBlock(255).setSoundType(soundStoneFootstep);
	chest.setDestroyTime(2.5f).setSoundType(soundWoodFootstep);
	lockedChest.setDestroyTime(0.0f).setLightEmission(15).setSoundType(soundWoodFootstep);
	trapdoor.setDestroyTime(3.0f).setSoundType(soundWoodFootstep);
	doorIron.setDestroyTime(5.0f).setSoundType(soundMetalFootstep);
	signPost.setDestroyTime(1.0f).setSoundType(soundWoodFootstep);
	signWall.setDestroyTime(1.0f).setSoundType(soundWoodFootstep);
	redstoneWire.setDestroyTime(0.0f).setSoundType(soundPowderFootstep);
	lever.setDestroyTime(0.5f).setSoundType(soundWoodFootstep);
	pressurePlateStone.setDestroyTime(0.5f).setSoundType(soundStoneFootstep);
	pressurePlateWood.setDestroyTime(0.5f).setSoundType(soundWoodFootstep);
	torchRedstoneIdle.setDestroyTime(0.0f).setLightEmission(0).setSoundType(soundWoodFootstep);
	torchRedstoneActive.setDestroyTime(0.0f).setLightEmission(7).setSoundType(soundWoodFootstep);
	buttonStone.setDestroyTime(0.5f).setSoundType(soundStoneFootstep);

	railPowered.setDestroyTime(0.7f).setSoundType(soundMetalFootstep);
	railDetector.setDestroyTime(0.7f).setSoundType(soundMetalFootstep);
	rail.setDestroyTime(0.7f).setSoundType(soundMetalFootstep);

	monsterEgg.setDestroyTime(0.75f);
	stoneBrick.setDestroyTime(1.5f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	hugeMushroomBrown.setDestroyTime(0.2f).setSoundType(soundWoodFootstep);
	hugeMushroomRed.setDestroyTime(0.2f).setSoundType(soundWoodFootstep);
	ironBars.setDestroyTime(5.0f).setExplodeable(10.0f).setSoundType(soundMetalFootstep);
	glassPane.setDestroyTime(0.3f).setSoundType(soundGlassFootstep);
	melon.setDestroyTime(1.0f).setSoundType(soundWoodFootstep);
	pumpkinStem.setDestroyTime(0.0f).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	melonStem.setDestroyTime(0.0f).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	vine.setDestroyTime(0.2f).setSoundType(soundGrassFootstep).setNotifyRenderOnDataChange();
	fenceGate.setDestroyTime(2.0f).setExplodeable(5.0f).setSoundType(soundWoodFootstep).setNotifyRenderOnDataChange();
	stairsBrick.setDestroyTime(2.0f).setExplodeable(10.0f).setLightBlock(255).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();
	mycelium.setDestroyTime(0.6f).setSoundType(soundGrassFootstep);
	waterlily.setDestroyTime(0.0f).setSoundType(soundGrassFootstep);
	netherBrick.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	netherFence.setDestroyTime(2.0f).setExplodeable(10.0f).setSoundType(soundStoneFootstep);
	stairsNetherBrick.setDestroyTime(2.0f).setExplodeable(10.0f).setLightBlock(255).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();
	netherWart.setNotifyRenderOnDataChange();
	endPortal.setLightEmission(15).setDestroyTime(-1.0f).setExplodeable(6000000.0f);
	endPortalFrame.setSoundType(soundGlassFootstep).setLightEmission(1).setDestroyTime(-1.0f).setExplodeable(6000000.0f).setNotifyRenderOnDataChange();
	endStone.setDestroyTime(3.0f).setExplodeable(15.0f).setSoundType(soundStoneFootstep);
	anvil.setDestroyTime(5.0f).setExplodeable(2000.0f).setSoundType(soundMetalFootstep).setLightBlock(0).setNotifyRenderOnDataChange();
	enchantTable.setDestroyTime(5.0f).setExplodeable(2000.0f).setLightBlock(0);
	brewingStand.setDestroyTime(0.5f).setLightEmission(1).setNotifyRenderOnDataChange();
	cauldron.setDestroyTime(2.0f).setNotifyRenderOnDataChange();
	dragonEgg.setDestroyTime(3.0f).setExplodeable(15.0f).setSoundType(soundStoneFootstep).setLightEmission(1);
	stairsStoneBrick.setDestroyTime(1.5f).setExplodeable(10.0f).setLightBlock(255).setSoundType(soundStoneFootstep).setNotifyRenderOnDataChange();

	Tile::lightBlock[8] = 3;
	Tile::lightBlock[9] = 3;
	Tile::lightBlock[10] = 255;
	Tile::lightBlock[11] = 255;

	Tile::lightEmission[10] = 15;
	Tile::lightEmission[11] = 15;


	rock.setDescriptionId(u"tile.stone");
	grass.setDescriptionId(u"tile.grass");
	dirt.setDescriptionId(u"tile.dirt");
	cobblestone.setDescriptionId(u"tile.stonebrick");
	wood.setDescriptionId(u"tile.wood");
	sapling.setDescriptionId(u"tile.sapling");
	bedrock.setDescriptionId(u"tile.bedrock");
	dispenser.setDescriptionId(u"tile.dispenser");
	sand.setDescriptionId(u"tile.sand");
	gravel.setDescriptionId(u"tile.gravel");
	goldOre.setDescriptionId(u"tile.oreGold");
	ironOre.setDescriptionId(u"tile.oreIron");
	coalOre.setDescriptionId(u"tile.oreCoal");
	treeTrunk.setDescriptionId(u"tile.log");
	leaves.setDescriptionId(u"tile.leaves");
	lapisOre.setDescriptionId(u"tile.oreLapis");
	noteBlock.setDescriptionId(u"tile.musicBlock");
	bed.setDescriptionId(u"tile.bed");
	railPowered.setDescriptionId(u"tile.goldenRail");
	railDetector.setDescriptionId(u"tile.detectorRail");
	rail.setDescriptionId(u"tile.rail");
	sandstone.setDescriptionId(u"tile.sandStone");
	tallGrass.setDescriptionId(u"tile.grass");
	deadBush.setDescriptionId(u"tile.deadbush");
	flower.setDescriptionId(u"tile.flower");
	rose.setDescriptionId(u"tile.rose");
	brownMushroom.setDescriptionId(u"tile.mushroom");
	redMushroom.setDescriptionId(u"tile.mushroom");
	slabDouble.setDescriptionId(u"tile.stoneSlab");
	slabSingle.setDescriptionId(u"tile.stoneSlab");
	mossyCobblestone.setDescriptionId(u"tile.stoneMoss");
	obsidian.setDescriptionId(u"tile.obsidian");
	diamondOre.setDescriptionId(u"tile.oreDiamond");
	workBench.setDescriptionId(u"tile.workbench");
	crops.setDescriptionId(u"tile.crops");
	farmland.setDescriptionId(u"tile.farmland");
	furnace.setDescriptionId(u"tile.furnace");
	furnaceLit.setDescriptionId(u"tile.furnace");
	redstoneOre.setDescriptionId(u"tile.oreRedstone");
	redstoneOreGlowing.setDescriptionId(u"tile.oreRedstone");
	snow.setDescriptionId(u"tile.snow");
	ice.setDescriptionId(u"tile.ice");
	cactus.setDescriptionId(u"tile.cactus");
	clay.setDescriptionId(u"tile.clay");
	reed.setDescriptionId(u"tile.reeds");
	pumpkin.setDescriptionId(u"tile.pumpkin");
	torch.setDescriptionId(u"tile.torch");
	fire.setDescriptionId(u"tile.fire");
	jukebox.setDescriptionId(u"tile.jukebox");
	tnt.setDescriptionId(u"tile.tnt");

	sponge.setDescriptionId(u"tile.sponge");
	glass.setDescriptionId(u"tile.glass");
	stainedGlass.setDescriptionId(u"tile.stainedGlass");
	concrete.setDescriptionId(u"tile.concrete");
	concretePowder.setDescriptionId(u"tile.concretePowder");
	lapisBlock.setDescriptionId(u"tile.blockLapis");
	cobweb.setDescriptionId(u"tile.web");
	wool.setDescriptionId(u"tile.cloth");
	goldBlock.setDescriptionId(u"tile.blockGold");
	ironBlock.setDescriptionId(u"tile.blockIron");
	brick.setDescriptionId(u"tile.brick");
	bookshelf.setDescriptionId(u"tile.bookshelf");
	diamondBlock.setDescriptionId(u"tile.blockDiamond");
	snowBlock.setDescriptionId(u"tile.snow");
	fence.setDescriptionId(u"tile.fence");
	doorWood.setDescriptionId(u"tile.doorWood");
	ladder.setDescriptionId(u"tile.ladder");
	stairsWood.setDescriptionId(u"tile.stairsWood");
	stairsStone.setDescriptionId(u"tile.stairsStone");
	chest.setDescriptionId(u"tile.chest");
	lockedChest.setDescriptionId(u"tile.lockedchest");
	trapdoor.setDescriptionId(u"tile.trapdoor");
	doorIron.setDescriptionId(u"tile.doorIron");
	netherrack.setDescriptionId(u"tile.hellrock");
	soulSand.setDescriptionId(u"tile.hellsand");
	glowstone.setDescriptionId(u"tile.lightgem");
	monsterEgg.setDescriptionId(u"tile.monsterStoneEgg");
	stoneBrick.setDescriptionId(u"tile.stonebricksmooth");
	hugeMushroomBrown.setDescriptionId(u"tile.mushroom");
	hugeMushroomRed.setDescriptionId(u"tile.mushroom");
	ironBars.setDescriptionId(u"tile.fenceIron");
	glassPane.setDescriptionId(u"tile.thinGlass");
	melon.setDescriptionId(u"tile.melon");
	pumpkinStem.setDescriptionId(u"tile.pumpkinStem");
	melonStem.setDescriptionId(u"tile.pumpkinStem");
	vine.setDescriptionId(u"tile.vine");
	fenceGate.setDescriptionId(u"tile.fenceGate");
	stairsBrick.setDescriptionId(u"tile.stairsBrick");
	stairsStoneBrick.setDescriptionId(u"tile.stairsStoneBrickSmooth");
	mycelium.setDescriptionId(u"tile.mycel");
	waterlily.setDescriptionId(u"tile.waterlily");
	netherBrick.setDescriptionId(u"tile.netherBrick");
	netherFence.setDescriptionId(u"tile.netherFence");
	stairsNetherBrick.setDescriptionId(u"tile.stairsNetherBrick");
	netherWart.setDescriptionId(u"tile.netherStalk");
	endPortalFrame.setDescriptionId(u"tile.endPortalFrame");
	endStone.setDescriptionId(u"tile.whiteStone");
	dragonEgg.setDescriptionId(u"tile.dragonEgg");
	brewingStand.setDescriptionId(u"tile.brewingStand");
	enchantTable.setDescriptionId(u"tile.enchantmentTable");
	anvil.setDescriptionId(u"tile.anvil");
	cauldron.setDescriptionId(u"tile.cauldron");
	portal.setDescriptionId(u"tile.portal");
	jackOLantern.setDescriptionId(u"tile.litpumpkin");
	mobSpawner.setDescriptionId(u"tile.mobSpawner");
	cake.setDescriptionId(u"tile.cake");
	signPost.setDescriptionId(u"tile.sign");
	signWall.setDescriptionId(u"tile.sign");
	repeaterIdle.setDescriptionId(u"tile.diode");
	repeaterActive.setDescriptionId(u"tile.diode");
	pistonBase.setDescriptionId(u"tile.pistonBase");
	pistonStickyBase.setDescriptionId(u"tile.pistonStickyBase");
	redstoneWire.setDescriptionId(u"tile.redstoneDust");
	lever.setDescriptionId(u"tile.lever");
	pressurePlateStone.setDescriptionId(u"tile.pressurePlate");
	pressurePlateWood.setDescriptionId(u"tile.pressurePlate");
	torchRedstoneIdle.setDescriptionId(u"tile.notGate");
	torchRedstoneActive.setDescriptionId(u"tile.notGate");
	buttonStone.setDescriptionId(u"tile.button");

	initTiles152();

	for (Tile *tile : tiles)
		if (tile != nullptr)
			translucent[tile->id] = !tile->material.blocksLight();
	translucent[0] = true;

	wood.setNotifyRenderOnDataChange();
	sapling.setNotifyRenderOnDataChange();
	water.setNotifyRenderOnDataChange();
	calmWater.setNotifyRenderOnDataChange();
	lava.setNotifyRenderOnDataChange();
	calmLava.setNotifyRenderOnDataChange();
	treeTrunk.setNotifyRenderOnDataChange();
	leaves.setNotifyRenderOnDataChange();
	dispenser.setNotifyRenderOnDataChange();
	noteBlock.setNotifyRenderOnDataChange();
	bed.setNotifyRenderOnDataChange();
	railPowered.setNotifyRenderOnDataChange();
	railDetector.setNotifyRenderOnDataChange();
	pistonStickyBase.setNotifyRenderOnDataChange();
	pistonBase.setNotifyRenderOnDataChange();
	pistonExtension.setNotifyRenderOnDataChange();
	wool.setNotifyRenderOnDataChange();
	torch.setNotifyRenderOnDataChange();
	fire.setNotifyRenderOnDataChange();
	stairsWood.setNotifyRenderOnDataChange();
	chest.setNotifyRenderOnDataChange();
	redstoneWire.setNotifyRenderOnDataChange();
	crops.setNotifyRenderOnDataChange();
	furnace.setNotifyRenderOnDataChange();
	furnaceLit.setNotifyRenderOnDataChange();
	signPost.setNotifyRenderOnDataChange();
	doorWood.setNotifyRenderOnDataChange();
	ladder.setNotifyRenderOnDataChange();
	rail.setNotifyRenderOnDataChange();
	stairsStone.setNotifyRenderOnDataChange();
	signWall.setNotifyRenderOnDataChange();
	lever.setNotifyRenderOnDataChange();
	pressurePlateStone.setNotifyRenderOnDataChange();
	doorIron.setNotifyRenderOnDataChange();
	pressurePlateWood.setNotifyRenderOnDataChange();
	redstoneOre.setNotifyRenderOnDataChange();
	redstoneOreGlowing.setNotifyRenderOnDataChange();
	torchRedstoneIdle.setNotifyRenderOnDataChange();
	torchRedstoneActive.setNotifyRenderOnDataChange();
	buttonStone.setNotifyRenderOnDataChange();
	jukebox.setNotifyRenderOnDataChange();
	fence.setNotifyRenderOnDataChange();
	pumpkin.setNotifyRenderOnDataChange();
	jackOLantern.setNotifyRenderOnDataChange();
	cake.setNotifyRenderOnDataChange();
	repeaterIdle.setNotifyRenderOnDataChange();
	repeaterActive.setNotifyRenderOnDataChange();
	lockedChest.setNotifyRenderOnDataChange();
	trapdoor.setNotifyRenderOnDataChange();

	applySoundGroups152();
}

void Tile::applySoundGroups152()
{
	static const std::pair<int_t, StepSound *> groups[] = {
		{1, &soundStoneFootstep},
		{2, &soundGrassFootstep},
		{3, &soundGravelFootstep},
		{4, &soundStoneFootstep},
		{5, &soundWoodFootstep},
		{6, &soundGrassFootstep},
		{7, &soundStoneFootstep},
		{12, &soundSandFootstep},
		{13, &soundGravelFootstep},
		{14, &soundStoneFootstep},
		{15, &soundStoneFootstep},
		{16, &soundStoneFootstep},
		{17, &soundWoodFootstep},
		{18, &soundGrassFootstep},
		{19, &soundGrassFootstep},
		{20, &soundGlassFootstep},
		{21, &soundStoneFootstep},
		{22, &soundStoneFootstep},
		{23, &soundStoneFootstep},
		{24, &soundStoneFootstep},
		{27, &soundMetalFootstep},
		{28, &soundMetalFootstep},
		{31, &soundGrassFootstep},
		{32, &soundGrassFootstep},
		{37, &soundGrassFootstep},
		{38, &soundGrassFootstep},
		{39, &soundGrassFootstep},
		{40, &soundGrassFootstep},
		{41, &soundMetalFootstep},
		{42, &soundMetalFootstep},
		{43, &soundStoneFootstep},
		{44, &soundStoneFootstep},
		{45, &soundStoneFootstep},
		{46, &soundGrassFootstep},
		{47, &soundWoodFootstep},
		{48, &soundStoneFootstep},
		{49, &soundStoneFootstep},
		{50, &soundWoodFootstep},
		{51, &soundWoodFootstep},
		{52, &soundMetalFootstep},
		{54, &soundWoodFootstep},
		{55, &soundPowderFootstep},
		{56, &soundStoneFootstep},
		{57, &soundMetalFootstep},
		{58, &soundWoodFootstep},
		{60, &soundGravelFootstep},
		{61, &soundStoneFootstep},
		{62, &soundStoneFootstep},
		{63, &soundWoodFootstep},
		{64, &soundWoodFootstep},
		{65, &soundLadderFootstep},
		{66, &soundMetalFootstep},
		{68, &soundWoodFootstep},
		{69, &soundWoodFootstep},
		{70, &soundStoneFootstep},
		{71, &soundMetalFootstep},
		{72, &soundWoodFootstep},
		{73, &soundStoneFootstep},
		{74, &soundStoneFootstep},
		{75, &soundWoodFootstep},
		{76, &soundWoodFootstep},
		{77, &soundStoneFootstep},
		{78, &soundSnowFootstep},
		{79, &soundGlassFootstep},
		{80, &soundSnowFootstep},
		{81, &soundClothFootstep},
		{82, &soundGravelFootstep},
		{83, &soundGrassFootstep},
		{84, &soundStoneFootstep},
		{85, &soundWoodFootstep},
		{86, &soundWoodFootstep},
		{87, &soundStoneFootstep},
		{88, &soundSandFootstep},
		{89, &soundGlassFootstep},
		{90, &soundGlassFootstep},
		{91, &soundWoodFootstep},
		{92, &soundClothFootstep},
		{93, &soundWoodFootstep},
		{94, &soundWoodFootstep},
		{95, &soundWoodFootstep},
		{96, &soundWoodFootstep},
		{98, &soundStoneFootstep},
		{99, &soundWoodFootstep},
		{100, &soundWoodFootstep},
		{101, &soundMetalFootstep},
		{102, &soundGlassFootstep},
		{103, &soundWoodFootstep},
		{104, &soundWoodFootstep},
		{105, &soundWoodFootstep},
		{106, &soundGrassFootstep},
		{107, &soundWoodFootstep},
		{110, &soundGrassFootstep},
		{111, &soundGrassFootstep},
		{112, &soundStoneFootstep},
		{113, &soundStoneFootstep},
		{120, &soundGlassFootstep},
		{121, &soundStoneFootstep},
		{122, &soundStoneFootstep},
		{123, &soundGlassFootstep},
		{124, &soundGlassFootstep},
		{125, &soundWoodFootstep},
		{126, &soundWoodFootstep},
		{127, &soundWoodFootstep},
		{129, &soundStoneFootstep},
		{130, &soundStoneFootstep},
		{133, &soundMetalFootstep},
		{140, &soundPowderFootstep},
		{143, &soundWoodFootstep},
		{144, &soundStoneFootstep},
		{145, &soundAnvilFootstep},
		{146, &soundWoodFootstep},
		{147, &soundWoodFootstep},
		{148, &soundWoodFootstep},
		{149, &soundWoodFootstep},
		{150, &soundWoodFootstep},
		{151, &soundWoodFootstep},
		{152, &soundMetalFootstep},
		{153, &soundStoneFootstep},
		{154, &soundWoodFootstep},
		{155, &soundStoneFootstep},
		{157, &soundMetalFootstep},
		{158, &soundStoneFootstep},
	};
	for (const auto &g : groups)
		if (tiles[g.first] != nullptr)
			tiles[g.first]->soundType = g.second;
}

Tile &Tile::setNotifyRenderOnDataChange()
{
	notifyRenderOnDataChange[id] = true;
	return *this;
}


const jstring Tile::TILE_DESCRIPTION_PREFIX = u"tile.";

Tile &Tile::setDescriptionId(const jstring &id)
{
	descriptionId = id;
	return *this;
}

Tile::Tile(int_t id, const Material &material) : material(material)
{
	if (tiles.at(id) != nullptr)
		throw std::runtime_error("Slot " + std::to_string(id) + " is already occupied");
	tiles[id] = this;

	this->id = id;

	setShape(0.0f, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f);

	updateCachedProperties();
	isEntityTile[id] = false;
	soundType = &soundPowderFootstep;
}

Tile::Tile(int_t id, int_t tex, const Material &material) : Tile(id, material)
{
	this->tex = tex;
}

Tile &Tile::setLightBlock(int_t lightBlock)
{
	Tile::lightBlock[id] = lightBlock;
	return *this;
}

Tile &Tile::setLightEmission(int_t lightEmission)
{
	Tile::lightEmission[id] = lightEmission;
	return *this;
}

Tile &Tile::setExplodeable(float resistance)
{
	explosionResistance = resistance * 3.0f;
	return *this;
}


bool Tile::isCubeShaped()
{
	return true;
}

Tile::Shape Tile::getRenderShape()
{
	return SHAPE_BLOCK;
}

Tile &Tile::setDestroyTime(float time)
{
	destroySpeed = time;

	if (explosionResistance < time * 5.0f)
		explosionResistance = time * 5.0f;
	return *this;
}

Tile &Tile::setSoundType(StepSound &sound)
{
	soundType = &sound;
	return *this;
}

void Tile::setTicking(bool ticking)

{
	shouldTick[id] = ticking;
}

void Tile::updateCachedProperties()
{
	solid[id] = isSolidRender();
	lightBlock[id] = isSolidRender() ? 255 : 0;
}

void Tile::setShape(float x0, float y0, float z0, float x1, float y1, float z1)
{
	xx0 = x0;
	yy0 = y0;
	zz0 = z0;
	xx1 = x1;
	yy1 = y1;
	zz1 = z1;
}

float Tile::getBrightness(LevelSource &level, int_t x, int_t y, int_t z)
{
	return level.getBrightness(x, y, z);
}

bool Tile::isFaceVisible(LevelSource &level, int_t x, int_t y, int_t z, Facing face)
{
	if (face == Facing::DOWN)
		y--;
	if (face == Facing::UP)
		y++;
	if (face == Facing::NORTH)
		z--;
	if (face == Facing::SOUTH)
		z++;
	if (face == Facing::WEST)
		x--;
	if (face == Facing::EAST)
		x++;
	return !level.isSolidTile(x, y, z);
}

bool Tile::shouldRenderFace(LevelSource &level, int_t x, int_t y, int_t z, Facing face)
{
	if (face == Facing::DOWN && yy0 > 0.0)
		return true;
	else if (face == Facing::UP && yy1 < 1.0)
		return true;
	else if (face == Facing::NORTH && zz0 > 0.0)
		return true;
	else if (face == Facing::SOUTH && zz1 < 1.0)
		return true;
	else if (face == Facing::WEST && xx0 > 0.0)
		return true;
	else if (face == Facing::EAST && xx1 < 1.0)
		return true;
	else
		return !level.isSolidTile(x, y, z);
}

int_t Tile::getTexture(LevelSource &level, int_t x, int_t y, int_t z, Facing face)
{
	return getTexture(face, level.getData(x, y, z));
}

int_t Tile::getTexture(Facing face, int_t data)
{
	return getTexture(face);
}

int_t Tile::getTexture(Facing face)
{
	return tex;
}

AABB *Tile::getTileAABB(Level &level, int_t x, int_t y, int_t z)
{
	return AABB::newTemp(x + xx0, y + yy0, z + zz0, x + xx1, y + yy1, z + zz1);
}

void Tile::addAABBs(Level &level, int_t x, int_t y, int_t z, AABB &bb, std::vector<AABB *> &aabbList)
{
	AABB *aabb = getAABB(level, x, y, z);
	if (aabb != nullptr && aabb->intersects(bb))
		aabbList.push_back(aabb);
}

AABB *Tile::getAABB(Level &level, int_t x, int_t y, int_t z)
{
	return AABB::newTemp(x + xx0, y + yy0, z + zz0, x + xx1, y + yy1, z + zz1);
}

bool Tile::isSolidRender()
{
	return true;
}

bool Tile::mayPick(int_t data, bool canPickLiquid)
{
	return mayPick();
}

bool Tile::mayPick()
{
	return true;
}

void Tile::tick(Level &level, int_t x, int_t y, int_t z, Random &random)
{

}

void Tile::animateTick(Level &level, int_t x, int_t y, int_t z, Random &random)
{

}

void Tile::destroy(Level &level, int_t x, int_t y, int_t z, int_t data)
{

}

void Tile::neighborChanged(Level &level, int_t x, int_t y, int_t z, int_t tile)
{

}

void Tile::addLights(Level &level, int_t x, int_t y, int_t z)
{

}

int_t Tile::getTickDelay()
{
	return 10;
}

void Tile::onPlace(Level &level, int_t x, int_t y, int_t z)
{

}

void Tile::onRemove(Level &level, int_t x, int_t y, int_t z)
{

}

int_t Tile::getResourceCount(Random &random)
{
	return 1;
}

int_t Tile::getResource(int_t data, Random &random)
{
	return id;
}

float Tile::getDestroyProgress(Player &player)
{
	if (destroySpeed < 0.0f)
		return 0.0f;

	if (!player.canDestroy(*this))
		return 1.0f / destroySpeed / 100.0f;

	return player.getDestroySpeed(*this) / destroySpeed / 30.0f;
}

void Tile::spawnResources(Level &level, int_t x, int_t y, int_t z, int_t data)
{
	spawnResources(level, x, y, z, data, 1.0f);
}

void Tile::spawnResources(Level &level, int_t x, int_t y, int_t z, int_t data, float chance)
{
	spawnResourcesBonus(level, x, y, z, data, chance, 0);
}

void Tile::spawnResourcesWithBonus(Level &level, int_t x, int_t y, int_t z, int_t data, int_t bonus)
{
	spawnResourcesBonus(level, x, y, z, data, 1.0f, bonus);
}

void Tile::spawnResourcesBonus(Level &level, int_t x, int_t y, int_t z, int_t data, float chance, int_t bonus)
{
	if (level.isOnline)
		return;

	int_t resourceCount = getResourceCountForLootBonus(bonus, level.random);
	for (int_t i = 0; i < resourceCount; ++i)
	{
		if (level.random.nextFloat() > chance)
			continue;

		int_t resource = getResource(data, level.random);
		if (resource <= 0)
			continue;

		float spread = 0.7f;
		double xo = static_cast<double>(level.random.nextFloat() * spread) + static_cast<double>(1.0f - spread) * 0.5;
		double yo = static_cast<double>(level.random.nextFloat() * spread) + static_cast<double>(1.0f - spread) * 0.5;
		double zo = static_cast<double>(level.random.nextFloat() * spread) + static_cast<double>(1.0f - spread) * 0.5;

		ItemInstance stack(resource, 1, getSpawnResourcesAuxValue(data));
		auto entity = std::make_shared<EntityItem>(level, x + xo, y + yo, z + zo, stack);
		entity->throwTime = 10;
		level.addEntity(entity);
	}
}

int_t Tile::getSpawnResourcesAuxValue(int_t data)
{
	return 0;
}

HitResult Tile::clip(Level &level, int_t x, int_t y, int_t z, Vec3 &from, Vec3 &to)
{
	updateShape(level, x, y, z);

	Vec3 *localFrom = from.add(-x, -y, -z);
	Vec3 *localTo = to.add(-x, -y, -z);
	Vec3 *cxx0 = localFrom->clipX(*localTo, xx0);
	Vec3 *cxx1 = localFrom->clipX(*localTo, xx1);
	Vec3 *cyy0 = localFrom->clipY(*localTo, yy0);
	Vec3 *cyy1 = localFrom->clipY(*localTo, yy1);
	Vec3 *czz0 = localFrom->clipZ(*localTo, zz0);
	Vec3 *czz1 = localFrom->clipZ(*localTo, zz1);

	if (!containsX(cxx0)) cxx0 = nullptr;
	if (!containsX(cxx1)) cxx1 = nullptr;
	if (!containsY(cyy0)) cyy0 = nullptr;
	if (!containsY(cyy1)) cyy1 = nullptr;
	if (!containsZ(czz0)) czz0 = nullptr;
	if (!containsZ(czz1)) czz1 = nullptr;

	Vec3 *pick = nullptr;
	if (cxx0 != nullptr && (pick == nullptr || localFrom->distanceTo(*cxx0) < localFrom->distanceTo(*pick))) pick = cxx0;
	if (cxx1 != nullptr && (pick == nullptr || localFrom->distanceTo(*cxx1) < localFrom->distanceTo(*pick))) pick = cxx1;
	if (cyy0 != nullptr && (pick == nullptr || localFrom->distanceTo(*cyy0) < localFrom->distanceTo(*pick))) pick = cyy0;
	if (cyy1 != nullptr && (pick == nullptr || localFrom->distanceTo(*cyy1) < localFrom->distanceTo(*pick))) pick = cyy1;
	if (czz0 != nullptr && (pick == nullptr || localFrom->distanceTo(*czz0) < localFrom->distanceTo(*pick))) pick = czz0;
	if (czz1 != nullptr && (pick == nullptr || localFrom->distanceTo(*czz1) < localFrom->distanceTo(*pick))) pick = czz1;
	if (pick == nullptr)
		return HitResult();

	Facing face = Facing::NONE;
	if (pick == cxx0)
		face = Facing::WEST;
	if (pick == cxx1)
		face = Facing::EAST;
	if (pick == cyy0)
		face = Facing::DOWN;
	if (pick == cyy1)
		face = Facing::UP;
	if (pick == czz0)
		face = Facing::NORTH;
	if (pick == czz1)
		face = Facing::SOUTH;

	return HitResult(x, y, z, face, *pick->add(x, y, z));
}

bool Tile::containsX(Vec3 *vec)
{
	if (vec == nullptr)
		return false;
	return vec->y >= yy0 && vec->y <= yy1 && vec->z >= zz0 && vec->z <= zz1;
}

bool Tile::containsY(Vec3 *vec)
{
	if (vec == nullptr)
		return false;
	return vec->x >= xx0 && vec->x <= xx1 && vec->z >= zz0 && vec->z <= zz1;
}

bool Tile::containsZ(Vec3 *vec)
{
	if (vec == nullptr)
		return false;
	return vec->x >= xx0 && vec->x <= xx1 && vec->y >= yy0 && vec->y <= yy1;
}

int_t Tile::getRenderLayer()
{
	return 0;
}

void Tile::stepOn(Level &level, int_t x, int_t y, int_t z, Entity &entity)
{

}

void Tile::setPlacedOnFace(Level &level, int_t x, int_t y, int_t z, Facing face)
{
	(void)level;
	(void)x;
	(void)y;
	(void)z;
	(void)face;
}

void Tile::setPlacedBy(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	(void)level;
	(void)x;
	(void)y;
	(void)z;
	(void)player;
}

void Tile::prepareRender(Level &level, int_t x, int_t y, int_t z)
{

}

void Tile::attack(Level &level, int_t x, int_t y, int_t z, Player &player)
{

}

bool Tile::use(Level &level, int_t x, int_t y, int_t z, Player &player)
{
	(void)level;
	(void)x;
	(void)y;
	(void)z;
	(void)player;
	return false;
}

void Tile::updateShape(LevelSource &level, int_t x, int_t y, int_t z)
{

}

int_t Tile::getColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	return 0xFFFFFF;
}

int_t Tile::getItemColor(int_t data)
{
	return 0xFFFFFF;
}

void Tile::entityInside(Level &level, int_t x, int_t y, int_t z, Entity &entity)
{

}

void Tile::updateDefaultShape()
{

}

bool Tile::mayPlace(Level &level, int_t x, int_t y, int_t z)
{
	(void)level;
	(void)x;
	(void)y;
	(void)z;
	return true;
}

void Tile::playerDestroy(Level &, int_t, int_t, int_t, int_t)
{
}

void Tile::harvestBlock(Level &level, Player &player, int_t x, int_t y, int_t z, int_t data)
{
	if (StatBase *stat = StatList::mineBlockStats[id])
		player.addStat(*stat, 1);
	// 1.0 afterMinedByPlayer: silk touch drops the block itself, otherwise fortune adds drops
	if (isSilkTouchable() && EnchantmentHelper::hasSilkTouch(player.inventory))
	{
		if (level.isOnline)
			return;
		int_t aux = Item::subtypeItems[id] ? data : 0;
		float spread = 0.7f;
		double xo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5;
		double yo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5;
		double zo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5;
		auto entity = std::make_shared<EntityItem>(level, x + xo, y + yo, z + zo, ItemInstance(id, 1, aux));
		entity->throwTime = 10;
		level.addEntity(entity);
		return;
	}
	spawnResourcesWithBonus(level, x, y, z, data, EnchantmentHelper::getDiggingLootBonus(player.inventory));
}



bool Tile::getSignal(Level &, int_t, int_t, int_t, int_t)
{
	return false;
}

bool Tile::getDirectSignal(Level &, int_t, int_t, int_t, int_t)
{
	return false;
}

void Tile::playBlock(Level &, int_t, int_t, int_t, int_t, int_t)
{
}

int_t Tile::getMobilityFlag() const
{
	return material.getMobilityFlag();
}

void Tile::popExperience(Level &level, int_t x, int_t y, int_t z, int_t amount)
{
	if (level.isOnline)
		return;
	while (amount > 0)
	{
		int_t value = ExperienceOrb::getExperienceValue(amount);
		amount -= value;
		level.addEntity(std::make_shared<ExperienceOrb>(level, x + 0.5, y + 0.5, z + 0.5, value));
	}
}

void Tile::popResource(Level &level, int_t x, int_t y, int_t z, const ItemInstance &stack)
{
	if (level.isOnline)
		return;
	float spread = 0.7f;
	float xo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5f;
	float yo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5f;
	float zo = level.random.nextFloat() * spread + (1.0f - spread) * 0.5f;
	auto entity = std::make_shared<EntityItem>(level, x + xo, y + yo, z + zo, stack);
	entity->throwTime = 10;
	level.addEntity(entity);
}
