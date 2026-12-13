#include "world/level/biome/Biome.h"
#include "world/entity/animal/MushroomCow.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

#include "world/entity/animal/Chicken.h"
#include "world/entity/animal/Cow.h"
#include "world/entity/animal/Pig.h"
#include "world/entity/animal/Sheep.h"
#include "world/entity/animal/Squid.h"
#include "world/entity/ambient/Bat.h"
#include "world/entity/animal/Wolf.h"
#include "world/entity/monster/Creeper.h"
#include "world/entity/monster/Enderman.h"
#include "world/entity/monster/Ghast.h"
#include "world/entity/monster/PigZombie.h"
#include "world/entity/monster/Skeleton.h"
#include "world/entity/monster/Slime.h"
#include "world/entity/monster/Spider.h"
#include "world/entity/monster/Zombie.h"
#include "world/entity/boss/EnderDragon.h"
#include "world/level/Level.h"
#include "world/level/levelgen/feature/EndPillarFeature.h"
#include "world/entity/item/EnderCrystal.h"
#include "world/level/tile/PaneTile.h"
#include "world/level/tile/StoneTile.h"
#include <algorithm>
#include <cmath>
#include "world/level/FoliageColor.h"
#include "world/level/GrassColor.h"
#include "world/level/LevelSource.h"
#include "world/level/biome/BiomeDecorator.h"
#include "world/level/biome/BiomeSource.h"
#include "world/level/levelgen/feature/BigTreeFeature.h"
#include "world/level/levelgen/feature/ForestFeature.h"
#include "world/level/levelgen/feature/SwampTreeFeature.h"
#include "world/level/levelgen/feature/Taiga1Feature.h"
#include "world/level/levelgen/feature/Taiga2Feature.h"
#include "world/level/levelgen/feature/TreeFeature.h"
#include "world/level/levelgen/feature/JungleFeatures.h"
#include "world/level/levelgen/feature/OreFeature.h"
#include "world/level/levelgen/feature/TallGrassFeature.h"
#include "world/entity/EntityIO.h"
#include "world/entity/monster/LavaSlime.h"
#include "world/level/tile/InfestedTile.h"
#include "world/level/tile/TallGrassTile.h"
#include "world/level/tile/Tile.h"
#include "world/level/tile/GrassTile.h"
#include "world/level/tile/DirtTile.h"
#include "world/level/tile/SandTile.h"
#include "world/level/tile/MyceliumTile.h"

std::array<Biome *, 256> Biome::biomes = {};

Biome *Biome::ocean = nullptr;
Biome *Biome::plains = nullptr;
Biome *Biome::desert = nullptr;
Biome *Biome::extremeHills = nullptr;
Biome *Biome::forest = nullptr;
Biome *Biome::taiga = nullptr;
Biome *Biome::swampland = nullptr;
Biome *Biome::river = nullptr;
Biome *Biome::hell = nullptr;
Biome *Biome::sky = nullptr;
Biome *Biome::frozenOcean = nullptr;
Biome *Biome::frozenRiver = nullptr;
Biome *Biome::icePlains = nullptr;
Biome *Biome::iceMountains = nullptr;
Biome *Biome::mushroomIsland = nullptr;
Biome *Biome::mushroomIslandShore = nullptr;
Biome *Biome::beach = nullptr;
Biome *Biome::desertHills = nullptr;
Biome *Biome::forestHills = nullptr;
Biome *Biome::taigaHills = nullptr;
Biome *Biome::extremeHillsEdge = nullptr;
Biome *Biome::jungle = nullptr;
Biome *Biome::jungleHills = nullptr;

namespace
{
	template <typename T>
	BiomeSpawnEntry spawn(int_t weight, int_t minCount, int_t maxCount)
	{
		BiomeSpawnEntry entry;
		entry.create = [](Level &level) -> std::shared_ptr<Mob> { return std::make_shared<T>(level); };
		entry.weight = weight;
		entry.minCount = minCount;
		entry.maxCount = maxCount;
		return entry;
	}

	// мобы, которых может ещё не быть в порту: создаём по имени из реестра, иначе пропуск
	BiomeSpawnEntry spawnByName(const jstring &name, int_t weight, int_t minCount, int_t maxCount)
	{
		BiomeSpawnEntry entry;
		entry.create = [name](Level &level) -> std::shared_ptr<Mob> { return std::dynamic_pointer_cast<Mob>(EntityIO::newEntity(name, level)); };
		entry.weight = weight;
		entry.minCount = minCount;
		entry.maxCount = maxCount;
		return entry;
	}

	// java.awt.Color.HSBtoRGB
	int_t hsbToRgb(float hue, float saturation, float brightness)
	{
		int_t r = 0, g = 0, b = 0;
		if (saturation == 0.0f)
		{
			r = g = b = static_cast<int_t>(brightness * 255.0f + 0.5f);
		}
		else
		{
			float h = (hue - std::floor(hue)) * 6.0f;
			float f = h - std::floor(h);
			float p = brightness * (1.0f - saturation);
			float q = brightness * (1.0f - saturation * f);
			float t = brightness * (1.0f - saturation * (1.0f - f));
			switch (static_cast<int_t>(h))
			{
			case 0: r = static_cast<int_t>(brightness * 255.0f + 0.5f); g = static_cast<int_t>(t * 255.0f + 0.5f); b = static_cast<int_t>(p * 255.0f + 0.5f); break;
			case 1: r = static_cast<int_t>(q * 255.0f + 0.5f); g = static_cast<int_t>(brightness * 255.0f + 0.5f); b = static_cast<int_t>(p * 255.0f + 0.5f); break;
			case 2: r = static_cast<int_t>(p * 255.0f + 0.5f); g = static_cast<int_t>(brightness * 255.0f + 0.5f); b = static_cast<int_t>(t * 255.0f + 0.5f); break;
			case 3: r = static_cast<int_t>(p * 255.0f + 0.5f); g = static_cast<int_t>(q * 255.0f + 0.5f); b = static_cast<int_t>(brightness * 255.0f + 0.5f); break;
			case 4: r = static_cast<int_t>(t * 255.0f + 0.5f); g = static_cast<int_t>(p * 255.0f + 0.5f); b = static_cast<int_t>(brightness * 255.0f + 0.5f); break;
			case 5: r = static_cast<int_t>(brightness * 255.0f + 0.5f); g = static_cast<int_t>(p * 255.0f + 0.5f); b = static_cast<int_t>(q * 255.0f + 0.5f); break;
			default: break;
			}
		}
		return static_cast<int_t>(0xFF000000u | static_cast<uint_t>(r) << 16 | static_cast<uint_t>(g) << 8 | static_cast<uint_t>(b));
	}

	class OceanBiome : public Biome
	{
	public:
		explicit OceanBiome(int_t id) : Biome(id) { friendlies.clear(); }
	};

	class PlainsBiome : public Biome
	{
	public:
		explicit PlainsBiome(int_t id) : Biome(id)
		{
			decorator->treeCount = -999;
			decorator->flowerCount = 4;
			decorator->grassCount = 10;
		}
	};

	class DesertBiome : public Biome
	{
	public:
		explicit DesertBiome(int_t id) : Biome(id)
		{
			friendlies.clear();
			topMaterial = static_cast<ubyte_t>(Tile::sand.id);
			material = static_cast<ubyte_t>(Tile::sand.id);
			decorator->treeCount = -999;
			decorator->deadBushCount = 2;
			decorator->reedsCount = 50;
			decorator->cactusCount = 10;
		}

		void decorate(Level &level, Random &random, int_t x, int_t z) override
		{
			Biome::decorate(level, random, x, z);
			if (random.nextInt(1000) == 0)
			{
				int_t wx = x + random.nextInt(16) + 8;
				int_t wz = z + random.nextInt(16) + 8;
				DesertWellFeature().place(level, random, wx, level.getHeightmap(wx, wz) + 1, wz);
			}
		}
	};

	class BeachBiome : public Biome
	{
	public:
		explicit BeachBiome(int_t id) : Biome(id)
		{
			friendlies.clear();
			topMaterial = static_cast<ubyte_t>(Tile::sand.id);
			material = static_cast<ubyte_t>(Tile::sand.id);
			decorator->treeCount = -999;
			decorator->deadBushCount = 0;
			decorator->reedsCount = 0;
			decorator->cactusCount = 0;
		}
	};

	class ExtremeHillsBiome : public Biome
	{
		OreFeature silverfishFeature;

	public:
		explicit ExtremeHillsBiome(int_t id) : Biome(id), silverfishFeature(Tile::monsterEgg.id, 8) {}

		void decorate(Level &level, Random &random, int_t x, int_t z) override
		{
			Biome::decorate(level, random, x, z);
			const int_t EMERALD_ORE = 129;
			int_t count = 3 + random.nextInt(6);
			for (int_t i = 0; i < count; i++)
			{
				int_t xx = x + random.nextInt(16);
				int_t yy = random.nextInt(28) + 4;
				int_t zz = z + random.nextInt(16);
				// изумрудная руда в горах
				if (level.getTile(xx, yy, zz) == Tile::rock.id)
					level.setTileAndDataNoUpdate(xx, yy, zz, EMERALD_ORE, 0);
			}
			for (int_t i = 0; i < 7; i++)
			{
				int_t xx = x + random.nextInt(16);
				int_t yy = random.nextInt(64);
				int_t zz = z + random.nextInt(16);
				silverfishFeature.place(level, random, xx, yy, zz);
			}
		}
	};

	class JungleBiome : public Biome
	{
		TallGrassFeature fern;
		GroundBushFeature bush;

	public:
		explicit JungleBiome(int_t id) : Biome(id), fern(Tile::tallGrass.id, 2), bush(3, 0)
		{
			decorator->treeCount = 50;
			decorator->grassCount = 25;
			decorator->flowerCount = 4;
			enemies.push_back(spawnByName(u"Ozelot", 2, 1, 1));
			friendlies.push_back(spawn<Chicken>(10, 4, 4));
		}

		Feature &getTreeFeature(Random &random) override
		{
			if (random.nextInt(10) == 0)
				return *fancyTree;
			if (random.nextInt(2) == 0)
				return bush;
			if (random.nextInt(3) == 0)
				jungleTree = std::make_unique<MegaTreeFeature>(false, 10 + random.nextInt(20), 3, 3);
			else
				jungleTree = std::make_unique<TreeFeature>(false, 4 + random.nextInt(7), 3, 3, true);
			return *jungleTree;
		}

		Feature &getGrassFeature(Random &random) override
		{
			return random.nextInt(4) == 0 ? static_cast<Feature &>(fern) : *grassFeature;
		}

		void decorate(Level &level, Random &random, int_t x, int_t z) override
		{
			Biome::decorate(level, random, x, z);
			VinesFeature vines;
			for (int_t i = 0; i < 50; i++)
			{
				int_t xx = x + random.nextInt(16) + 8;
				int_t zz = z + random.nextInt(16) + 8;
				vines.place(level, random, xx, 64, zz);
			}
		}

	private:
		std::unique_ptr<Feature> jungleTree;
	};

	class ForestBiome : public Biome
	{
	public:
		explicit ForestBiome(int_t id) : Biome(id)
		{
			friendlies.push_back(spawn<Wolf>(5, 4, 4));
			decorator->treeCount = 10;
			decorator->grassCount = 2;
		}

		Feature &getTreeFeature(Random &random) override
		{
			if (random.nextInt(5) == 0)
				return *birchTree;
			return random.nextInt(10) == 0 ? *fancyTree : *normalTree;
		}
	};

	class TaigaBiome : public Biome
	{
	private:
		Taiga1Feature pine;
		Taiga2Feature spruce;

	public:
		explicit TaigaBiome(int_t id) : Biome(id)
		{
			friendlies.push_back(spawn<Wolf>(8, 4, 4));
			decorator->treeCount = 10;
			decorator->grassCount = 1;
		}

		Feature &getTreeFeature(Random &random) override
		{
			if (random.nextInt(3) == 0)
				return pine;
			return spruce;
		}
	};

	class SwampBiome : public Biome
	{
	public:
		explicit SwampBiome(int_t id) : Biome(id)
		{
			decorator->treeCount = 2;
			decorator->flowerCount = -999;
			decorator->deadBushCount = 1;
			decorator->mushroomCount = 8;
			decorator->reedsCount = 10;
			decorator->clayCount = 1;
			decorator->waterlilyCount = 4;
			waterColor = 14745518;
			enemies.push_back(spawn<Slime>(1, 1, 1));
		}

		Feature &getTreeFeature(Random &random) override
		{
			(void)random;
			return *swampTree;
		}

		int_t getGrassColor(LevelSource &level, int_t x, int_t y, int_t z) override
		{
			double t = level.getBiomeSource().getTemperature(x, y, z);
			double d = level.getBiomeSource().getDownfall(x, z);
			return ((GrassColor::get(t, d) & 0xFEFEFE) + 5115470) / 2;
		}

		int_t getFolageColor(LevelSource &level, int_t x, int_t y, int_t z) override
		{
			double t = level.getBiomeSource().getTemperature(x, y, z);
			double d = level.getBiomeSource().getDownfall(x, z);
			return ((FoliageColor::get(t, d) & 0xFEFEFE) + 5115470) / 2;
		}
	};

	class RiverBiome : public Biome
	{
	public:
		explicit RiverBiome(int_t id) : Biome(id) { friendlies.clear(); }
	};

	class HellBiome : public Biome
	{
	public:
		explicit HellBiome(int_t id) : Biome(id)
		{
			enemies.clear();
			friendlies.clear();
			waterFriendlies.clear();
			enemies.push_back(spawn<Ghast>(50, 4, 4));
			enemies.push_back(spawn<PigZombie>(100, 4, 4));
			enemies.push_back(spawn<LavaSlime>(1, 4, 4));
		}
	};

	// Энд с 1.9: десять обсидиановых столбов кругом вокруг 0,0 (радиус 28, в 1.9 был 42 - слишком редко), у каждого свои толщина
	// (2-4) и высота (76-103), на вершине бедрок и кристалл, два кристалла в клетках из прутьев.
	// порядок высот перемешан от сида мира. каждый чанк при украшении ставит только свою часть
	// столбов (полосу x, z от xo + 8 до xo + 23), поэтому соседние чанки не генерируются заодно.
	struct EndSpike
	{
		int_t x, z, radius, height;
		bool guarded;
	};

	const std::vector<EndSpike> &endSpikes(long_t seed)
	{
		static long_t cachedSeed = 0;
		static std::vector<EndSpike> spikes;
		if (!spikes.empty() && cachedSeed == seed)
			return spikes;
		cachedSeed = seed;
		spikes.clear();
		int_t order[10] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9 };
		Random shuffle(seed);
		for (int_t i = 9; i > 0; --i)
		{
			int_t j = shuffle.nextInt(i + 1);
			int_t t = order[i];
			order[i] = order[j];
			order[j] = t;
		}
		const double pi = 3.14159265358979323846;
		const double SPIKE_RING = 28.0;
		for (int_t i = 0; i < 10; ++i)
		{
			double a = 2.0 * (-pi + (pi / 10.0) * i);
			int_t k = order[i];
			spikes.push_back({ static_cast<int_t>(std::floor(SPIKE_RING * std::cos(a))), static_cast<int_t>(std::floor(SPIKE_RING * std::sin(a))), 2 + k / 3, 76 + k * 3, k == 1 || k == 2 });
		}
		return spikes;
	}

	class EndIslandDecorator : public BiomeDecorator
	{
	public:
		explicit EndIslandDecorator(Biome &biome) : BiomeDecorator(biome) {}

	protected:
		void placeSpikes()
		{
			int_t x0 = xo + 8, x1 = xo + 23, z0 = zo + 8, z1 = zo + 23;
			for (const EndSpike &s : endSpikes(level->seed))
			{
				int_t r = s.radius;
				if (s.x + r + 2 < x0 || s.x - r - 2 > x1 || s.z + r + 2 < z0 || s.z - r - 2 > z1)
					continue;
				for (int_t x = std::max(s.x - r, x0); x <= std::min(s.x + r, x1); ++x)
					for (int_t z = std::max(s.z - r, z0); z <= std::min(s.z + r, z1); ++z)
					{
						int_t dx = x - s.x, dz = z - s.z;
						if (dx * dx + dz * dz > r * r + 1)
							continue;
						for (int_t y = 0; y < s.height; ++y)
							level->setTileNoUpdate(x, y, z, Tile::obsidian.id);
						for (int_t y = s.height; y < s.height + 10 && y < Level::DEPTH; ++y)
							level->setTileNoUpdate(x, y, z, 0);
					}
				if (s.guarded)
				{
					for (int_t dx = -2; dx <= 2; ++dx)
						for (int_t dz = -2; dz <= 2; ++dz)
							for (int_t dy = 0; dy <= 3; ++dy)
							{
								int_t x = s.x + dx, z = s.z + dz;
								if (x < x0 || x > x1 || z < z0 || z > z1)
									continue;
								if (dx == -2 || dx == 2 || dz == -2 || dz == 2 || dy == 3)
									level->setTileNoUpdate(x, s.height + dy, z, Tile::ironBars.id);
							}
				}
				if (s.x >= x0 && s.x <= x1 && s.z >= z0 && s.z <= z1)
				{
					level->setTileNoUpdate(s.x, s.height, s.z, Tile::bedrock.id);
					auto crystal = std::make_shared<EnderCrystal>(*level);
					crystal->moveTo(s.x + 0.5, s.height + 1, s.z + 0.5, random->nextFloat() * 360.0f, 0.0f);
					level->addEntity(crystal);
				}
			}
		}

		void decorate() override
		{
			decorateOres();
			placeSpikes();
			if (xo == 0 && zo == 0)
			{
				auto dragon = std::make_shared<EnderDragon>(*level);
				dragon->moveTo(0.0, 128.0, 0.0, random->nextFloat() * 360.0f, 0.0f);
				level->addEntity(dragon);
			}
		}
	};

	class SkyBiome : public Biome
	{
	public:
		explicit SkyBiome(int_t id) : Biome(id)
		{
			enemies.clear();
			friendlies.clear();
			waterFriendlies.clear();
			enemies.push_back(spawn<Enderman>(10, 4, 4));
			topMaterial = static_cast<ubyte_t>(Tile::dirt.id);
			material = static_cast<ubyte_t>(Tile::dirt.id);
			decorator = std::make_unique<EndIslandDecorator>(*this);
		}

		int_t getSkyColor(float temperature) override
		{
			(void)temperature;
			return 0;
		}
	};

	class IceBiome : public Biome
	{
	public:
		explicit IceBiome(int_t id) : Biome(id) {}
	};

	class MushroomBiome : public Biome
	{
	public:
		explicit MushroomBiome(int_t id) : Biome(id)
		{
			decorator->treeCount = -100;
			decorator->flowerCount = -100;
			decorator->grassCount = -100;
			decorator->mushroomCount = 1;
			decorator->hugeMushrooms = 1;
			topMaterial = static_cast<ubyte_t>(Tile::mycelium.id);
			enemies.clear();
			friendlies.clear();
			waterFriendlies.clear();
			friendlies.push_back(spawn<MushroomCow>(8, 4, 8));
		}
	};
}

Biome::Biome(int_t id) : id(id)
{
	topMaterial = static_cast<ubyte_t>(Tile::grass.id);
	material = static_cast<ubyte_t>(Tile::dirt.id);
	normalTree = std::make_unique<TreeFeature>();
	fancyTree = std::make_unique<BigTreeFeature>();
	birchTree = std::make_unique<ForestFeature>();
	swampTree = std::make_unique<SwampTreeFeature>();
	grassFeature = std::make_unique<TallGrassFeature>(Tile::tallGrass.id, 1);
	biomes[id] = this;
	decorator = std::make_unique<BiomeDecorator>(*this);

	friendlies.push_back(spawn<Sheep>(12, 4, 4));
	friendlies.push_back(spawn<Pig>(10, 4, 4));
	friendlies.push_back(spawn<Chicken>(10, 4, 4));
	friendlies.push_back(spawn<Cow>(8, 4, 4));
	enemies.push_back(spawn<Spider>(10, 4, 4));
	enemies.push_back(spawn<Zombie>(10, 4, 4));
	enemies.push_back(spawn<Skeleton>(10, 4, 4));
	enemies.push_back(spawn<Creeper>(10, 4, 4));
	enemies.push_back(spawn<Slime>(10, 4, 4));
	enemies.push_back(spawn<Enderman>(1, 1, 4));
	waterFriendlies.push_back(spawn<Squid>(10, 4, 4));
	ambientFriendlies.push_back(spawn<Bat>(10, 8, 8));
}

Biome::~Biome() = default;

void Biome::init()
{
	if (ocean != nullptr)
		return;
	ocean = &(new OceanBiome(0))->setColor(112).setName(u"Ocean").setDepthAndScale(-1.0f, 0.4f);
	plains = &(new PlainsBiome(1))->setColor(9286496).setName(u"Plains").setTemperatureAndDownfall(0.8f, 0.4f);
	desert = &(new DesertBiome(2))->setColor(16421912).setName(u"Desert").setNoRain().setTemperatureAndDownfall(2.0f, 0.0f).setDepthAndScale(0.1f, 0.2f);
	extremeHills = &(new ExtremeHillsBiome(3))->setColor(6316128).setName(u"Extreme Hills").setDepthAndScale(0.3f, 1.5f).setTemperatureAndDownfall(0.2f, 0.3f);
	forest = &(new ForestBiome(4))->setColor(353825).setName(u"Forest").setLeafColor(5159473).setTemperatureAndDownfall(0.7f, 0.8f);
	taiga = &(new TaigaBiome(5))->setColor(747097).setName(u"Taiga").setLeafColor(5159473).setSnowCovered().setTemperatureAndDownfall(0.05f, 0.8f).setDepthAndScale(0.1f, 0.4f);
	swampland = &(new SwampBiome(6))->setColor(522674).setName(u"Swampland").setLeafColor(9154376).setDepthAndScale(-0.2f, 0.1f).setTemperatureAndDownfall(0.8f, 0.9f);
	river = &(new RiverBiome(7))->setColor(255).setName(u"River").setDepthAndScale(-0.5f, 0.0f);
	hell = &(new HellBiome(8))->setColor(16711680).setName(u"Hell").setNoRain().setTemperatureAndDownfall(2.0f, 0.0f);
	sky = &(new SkyBiome(9))->setColor(8421631).setName(u"Sky").setNoRain();
	frozenOcean = &(new OceanBiome(10))->setColor(9474208).setName(u"FrozenOcean").setSnowCovered().setDepthAndScale(-1.0f, 0.5f).setTemperatureAndDownfall(0.0f, 0.5f);
	frozenRiver = &(new RiverBiome(11))->setColor(10526975).setName(u"FrozenRiver").setSnowCovered().setDepthAndScale(-0.5f, 0.0f).setTemperatureAndDownfall(0.0f, 0.5f);
	icePlains = &(new IceBiome(12))->setColor(16777215).setName(u"Ice Plains").setSnowCovered().setTemperatureAndDownfall(0.0f, 0.5f);
	iceMountains = &(new IceBiome(13))->setColor(10526880).setName(u"Ice Mountains").setSnowCovered().setDepthAndScale(0.3f, 1.3f).setTemperatureAndDownfall(0.0f, 0.5f);
	mushroomIsland = &(new MushroomBiome(14))->setColor(16711935).setName(u"MushroomIsland").setTemperatureAndDownfall(0.9f, 1.0f).setDepthAndScale(0.2f, 1.0f);
	mushroomIslandShore = &(new MushroomBiome(15))->setColor(10486015).setName(u"MushroomIslandShore").setTemperatureAndDownfall(0.9f, 1.0f).setDepthAndScale(-1.0f, 0.1f);
	beach = &(new BeachBiome(16))->setColor(16440917).setName(u"Beach").setTemperatureAndDownfall(0.8f, 0.4f).setDepthAndScale(0.0f, 0.1f);
	desertHills = &(new DesertBiome(17))->setColor(13786898).setName(u"DesertHills").setNoRain().setTemperatureAndDownfall(2.0f, 0.0f).setDepthAndScale(0.3f, 0.8f);
	forestHills = &(new ForestBiome(18))->setColor(2250012).setName(u"ForestHills").setLeafColor(5159473).setTemperatureAndDownfall(0.7f, 0.8f).setDepthAndScale(0.3f, 0.7f);
	taigaHills = &(new TaigaBiome(19))->setColor(1456435).setName(u"TaigaHills").setSnowCovered().setLeafColor(5159473).setTemperatureAndDownfall(0.05f, 0.8f).setDepthAndScale(0.3f, 0.8f);
	extremeHillsEdge = &(new ExtremeHillsBiome(20))->setColor(7501978).setName(u"Extreme Hills Edge").setDepthAndScale(0.2f, 0.8f).setTemperatureAndDownfall(0.2f, 0.3f);
	jungle = &(new JungleBiome(21))->setColor(5470985).setName(u"Jungle").setLeafColor(5470985).setTemperatureAndDownfall(1.2f, 0.9f).setDepthAndScale(0.2f, 0.4f);
	jungleHills = &(new JungleBiome(22))->setColor(2900485).setName(u"JungleHills").setLeafColor(5470985).setTemperatureAndDownfall(1.2f, 0.9f).setDepthAndScale(1.8f, 0.5f);
}

Biome &Biome::setTemperatureAndDownfall(float temperature, float downfall)
{
	if (temperature > 0.1f && temperature < 0.2f)
		throw std::invalid_argument("Please avoid temperatures in the range 0.1 - 0.2 because of snow");
	this->temperature = temperature;
	this->downfall = downfall;
	return *this;
}

Biome &Biome::setDepthAndScale(float depth, float scale)
{
	this->depth = depth;
	this->scale = scale;
	return *this;
}

Feature &Biome::getTreeFeature(Random &random)
{
	return random.nextInt(10) == 0 ? *fancyTree : *normalTree;
}

Feature &Biome::getGrassFeature(Random &random)
{
	(void)random;
	return *grassFeature;
}

int_t Biome::getSkyColor(float temperature)
{
	temperature /= 3.0f;
	temperature = std::max(-1.0f, std::min(1.0f, temperature));
	return hsbToRgb(0.62222224f - temperature * 0.05f, 0.5f + temperature * 0.1f, 1.0f);
}

const std::vector<BiomeSpawnEntry> &Biome::getMobs(MobCategory category) const
{
	if (category == MobCategory::Monster)
		return enemies;
	if (category == MobCategory::Creature)
		return friendlies;
	if (category == MobCategory::Ambient)
		return ambientFriendlies;
	return waterFriendlies;
}

void Biome::decorate(Level &level, Random &random, int_t x, int_t z)
{
	decorator->decorate(level, random, x, z);
}

int_t Biome::getGrassColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	double t = level.getBiomeSource().getTemperature(x, y, z);
	double d = level.getBiomeSource().getDownfall(x, z);
	return GrassColor::get(t, d);
}

int_t Biome::getFolageColor(LevelSource &level, int_t x, int_t y, int_t z)
{
	double t = level.getBiomeSource().getTemperature(x, y, z);
	double d = level.getBiomeSource().getDownfall(x, z);
	return FoliageColor::get(t, d);
}
