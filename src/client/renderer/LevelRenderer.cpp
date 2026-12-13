#include "client/particle/FireworksParticles.h"
#include "client/particle/TerrainParticle.h"
#include "client/model/BookModel.h"
#include "client/renderer/rt/RayTracer.h"
#include "world/level/tile/EnchantmentTableTile.h"
#include <cmath>
#include "java/String.h"
#include "java/System.h"
#include "world/level/tile/entity/EndPortalTileEntity.h"
#include "pc/OpenGL.h"
#include "client/renderer/LevelRenderer.h"
#include "client/Lighting.h"

#include <algorithm>
#include <limits>

#include "client/Minecraft.h"
#include "client/OpenGLCapabilities.h"
#include "client/renderer/DirtyChunkSorter.h"
#include "client/renderer/DistanceChunkSorter.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"

#include "client/particle/BubbleParticle.h"
#include "client/particle/SplashParticle.h"
#include "client/particle/SmokeParticle.h"
#include "client/particle/FlameParticle.h"
#include "client/particle/LavaParticle.h"
#include "client/particle/ExplodeParticle.h"
#include "client/particle/RedDustParticle.h"
#include "client/particle/PortalParticle.h"
#include "client/particle/HeartParticle.h"
#include "client/particle/NoteParticle.h"
#include "client/particle/ItemParticle.h"
#include "java/Math.h"
#include "world/item/Item.h"
#include "world/item/ItemInstance.h"
#include "world/item/Items.h"
#include "world/item/RecordItem.h"
#include "client/renderer/SignRenderer.h"
#include "client/renderer/entity/PistonTileEntityRenderer.h"
#include "world/entity/EntityIO.h"
#include "world/level/tile/entity/MobSpawnerTileEntity.h"
#include "world/level/tile/entity/SignTileEntity.h"
#include "world/level/tile/entity/ChestTileEntity.h"
#include "world/level/tile/entity/EnderChestTileEntity.h"
#include "world/level/tile/entity/SkullTileEntity.h"
#include "client/model/SkullModel.h"
#include "client/renderer/BeaconRenderer.h"
#include "world/level/tile/entity/BeaconTileEntity.h"
#include "client/model/ChestModel.h"
#include "world/level/tile/entity/PistonTileEntity.h"

#include "world/level/tile/Tile.h"
#include "world/level/tile/LeafTile.h"

#include "util/Mth.h"
#include "util/Memory.h"
#include "client/particle/CritParticle.h"
#include "client/particle/SpellParticle.h"
#include "world/item/PotionItem.h"
#include "client/particle/NewParticles.h"

LevelRenderer::LevelRenderer(Minecraft &mc, Textures &textures) : mc(mc), textures(textures)
{
	// enough lists for the widest grid: (2 * 64 + 1)^2 columns of 8 sections, 3 lists each
	int_t maxWidth = Options::ENGINE_RENDER_CHUNKS * 2 + 1;
	chunkLists = MemoryTracker::genLists(maxWidth * maxWidth * 8 * 3);
	occlusionCheck = false;

	starList = MemoryTracker::genLists(3);

	glPushMatrix();

	glNewList(starList, GL_COMPILE);
	renderStars();
	glEndList();

	glPopMatrix();

	Tesselator &t = Tesselator::instance;
	skyList = starList + 1;
	glNewList(skyList, GL_COMPILE);

	int_t s = 64;
	int_t d = 256 / s + 2;
	float yy = 16.0f;

	for (int_t xx = -s * d; xx <= s * d; xx += s)
	{
		for (int_t zz = -s * d; zz <= s * d; zz += s)
		{
			t.begin();
			t.vertex(xx + 0, yy, zz + 0);
			t.vertex(xx + s, yy, zz + 0);
			t.vertex(xx + s, yy, zz + s);
			t.vertex(xx + 0, yy, zz + s);
			t.end();
		}
	}

	glEndList();

	darkList = starList + 2;
	glNewList(darkList, GL_COMPILE);

	yy = -16.0f;
	t.begin();
	for (int_t xx = -s * d; xx <= s * d; xx += s)
	{
		for (int_t zz = -s * d; zz <= s * d; zz += s)
		{
			t.vertex(xx + s, yy, zz + 0);
			t.vertex(xx + 0, yy, zz + 0);
			t.vertex(xx + 0, yy, zz + s);
			t.vertex(xx + s, yy, zz + s);
		}
	}
	t.end();

	glEndList();

	pistonRenderer = std::make_unique<PistonTileEntityRenderer>(&textures);
	ChestRenderer::setTextures(textures);
}

void LevelRenderer::renderStars()
{
	Random random = Random(10842L);
	Tesselator &t = Tesselator::instance;
	t.begin();

	for (int i = 0; i < 1500; i++)
	{
		double x = (random.nextFloat() * 2.0f - 1.0f);
		double y = (random.nextFloat() * 2.0f - 1.0f);
		double z = (random.nextFloat() * 2.0f - 1.0f);
		double ss = (0.25F + random.nextFloat() * 0.25F);
		double d = x * x + y * y + z * z;
		if (d < 1.0 && d > 0.01)
		{
			d = 1.0 / std::sqrt(d);
			x *= d;
			y *= d;
			z *= d;
			double xp = x * 100.0;
			double yp = y * 100.0;
			double zp = z * 100.0;
			double yRot = std::atan2(x, z);
			double ySin = std::sin(yRot);
			double yCos = std::cos(yRot);
			double xRot = std::atan2(std::sqrt(x * x + z * z), y);
			double xSin = std::sin(xRot);
			double xCos = std::cos(xRot);
			double zRot = random.nextDouble() * 3.141592653589793 * 2.0;
			double zSin = std::sin(zRot);
			double zCos = std::cos(zRot);

			for (int c = 0; c < 4; c++)
			{
				double ___xo = 0.0;
				double ___yo = ((c & 2) - 1) * ss;
				double ___zo = ((c + 1 & 2) - 1) * ss;
				double __yo = ___yo * zCos - ___zo * zSin;
				double __zo = ___zo * zCos + ___yo * zSin;
				double _yo = __yo * xSin + ___xo * xCos;
				double _xo = ___xo * xSin - __yo * xCos;
				double xo = _xo * ySin - __zo * yCos;
				double zo = __zo * ySin + _xo * yCos;
				t.vertex(xp + xo, yp + _yo, zp + zo);
			}
		}
	}

	t.end();
}

void LevelRenderer::setLevel(std::shared_ptr<Level> level)
{
	this->tileRenderer.reset();

	if (this->level != nullptr)
		this->level->removeListener(*this);

	xOld = -9999.0;
	yOld = -9999.0;
	zOld = -9999.0;

	EntityRenderDispatcher::instance.setLevel(level);

	this->level = level;
	this->tileRenderer = std::make_unique<TileRenderer>(this->level.get(), false);
	spawnerRenderMobs.clear();
	if (pistonRenderer != nullptr)
		pistonRenderer->setLevel(this->level.get());
	if (level != nullptr)
	{
		level->addListener(*this);
		allChanged();
	}
}

void LevelRenderer::allChanged()
{
	Tile::leaves.setFancy(mc.options.fancyGraphics);
	lastViewDistance = mc.options.renderRadius();
	occlusionCheck = mc.options.advancedOpengl && OpenGLCapabilities::hasOcclusionChecks();

	if (!occlusionCheckIds.empty())
	{
		glDeleteQueries(static_cast<GLsizei>(occlusionCheckIds.size()), reinterpret_cast<const GLuint *>(occlusionCheckIds.data()));
		occlusionCheckIds.clear();
	}

	for (auto &chunk : chunks)
		chunk->remove();
	chunks.clear();

	int_t dist = lastViewDistance * 32;  // across, in blocks

	xChunks = dist / 16 + 1;
	yChunks = 8;
	zChunks = dist / 16 + 1;

	int_t chunkCount = xChunks * yChunks * zChunks;
	if (occlusionCheck)
	{
		occlusionCheckIds.resize(chunkCount);
		glGenQueries(static_cast<GLsizei>(occlusionCheckIds.size()), reinterpret_cast<GLuint *>(occlusionCheckIds.data()));
	}

	chunks.resize(chunkCount);
	sortedChunks.resize(chunkCount);

	int_t id = 0;
	int_t count = 0;

	xMinChunk = 0;
	yMinChunk = 0;
	zMinChunk = 0;
	xMaxChunk = xChunks;
	yMaxChunk = yChunks;
	zMaxChunk = zChunks;

	for (auto &chunk : dirtyChunks)
		chunk->dirty = false;
	dirtyChunks.clear();

	renderableTileEntities.clear();

	for (int_t x = 0; x < xChunks; x++)
	{
		for (int_t y = 0; y < yChunks; y++)
		{
			for (int_t z = 0; z < zChunks; z++)
			{
				auto chunk = Util::make_shared<Chunk>(*level, renderableTileEntities, x * 16, y * 16, z * 16, 16, chunkLists + id, mc.options.ambientOcclusion, mc.options.fancyGraphics);
				chunks[(z * yChunks + y) * xChunks + x] = chunk;

				if (occlusionCheck)
					chunk->occlusion_id = occlusionCheckIds[count];
				chunk->occlusion_querying = false;
				chunk->occlusion_visible = true;
				chunk->visible = true;
				chunk->id = count++;
				chunk->setDirty();

				sortedChunks[(z * yChunks + y) * xChunks + x] = chunk;
				dirtyChunks.push_back(chunk);

				id += 3;
			}
		}
	}

	if (level != nullptr)
	{
		auto &player = mc.player;
		if (player != nullptr)
		{
			resortChunks(Mth::floor(player->x), Mth::floor(player->y), Mth::floor(player->z));
			std::sort(sortedChunks.begin(), sortedChunks.end(), DistanceChunkSorter(*player));
		}
	}

	noEntityRenderFrames = 2;
}

void LevelRenderer::renderEntities(Vec3 &cam, Culler &culler, float a)
{
	if (noEntityRenderFrames > 0)
	{
		noEntityRenderFrames--;
		return;
	}

	EntityRenderDispatcher::instance.prepare(level, textures, *mc.font, mc.player, mc.options, a);
	totalEntities = 0;
	renderedEntities = 0;
	culledEntities = 0;

	auto &player = *mc.player;
	EntityRenderDispatcher::xOff = player.xOld + (player.x - player.xOld) * a;
	EntityRenderDispatcher::yOff = player.yOld + (player.y - player.yOld) * a;
	EntityRenderDispatcher::zOff = player.zOld + (player.z - player.zOld) * a;

	const auto &entities = level->getAllEntities();
	for (auto &entity : level->getWeatherEffects())
	{
		renderedEntities++;
		if (entity->shouldRender(cam))
			EntityRenderDispatcher::instance.render(*entity, a);
	}

	for (auto &entity : entities)
	{
		if (entity->shouldRender(cam) && (entity->noCulling || culler.isVisible(entity->bb)) && (entity != mc.player || mc.options.thirdPersonView) && level->hasChunkAt(Mth::floor(entity->x), Mth::floor(entity->y), Mth::floor(entity->z)))
		{
			renderedEntities++;
			EntityRenderDispatcher::instance.render(*entity, a);
		}
	}


	for (auto &tileEntity : renderableTileEntities)
	{
		if (auto chest = std::dynamic_pointer_cast<ChestTileEntity>(tileEntity))
		{
			float brightness = level->getBrightness(chest->x, chest->y, chest->z);
			glColor3f(brightness, brightness, brightness);
			ChestRenderer::render(chest.get(), level->getData(chest->x, chest->y, chest->z), chest->x - EntityRenderDispatcher::xOff,
				chest->y - EntityRenderDispatcher::yOff, chest->z - EntityRenderDispatcher::zOff, a, mc.textures);
			glColor3f(1.0f, 1.0f, 1.0f);
		}

		if (auto beaconEntity = std::dynamic_pointer_cast<BeaconTileEntity>(tileEntity))
			BeaconRenderer::render(*beaconEntity, level->time, beaconEntity->x - EntityRenderDispatcher::xOff, beaconEntity->y - EntityRenderDispatcher::yOff,
				beaconEntity->z - EntityRenderDispatcher::zOff, a, mc.textures);

		if (auto skull = std::dynamic_pointer_cast<SkullTileEntity>(tileEntity))
		{
			float brightness = level->getBrightness(skull->x, skull->y, skull->z);
			glColor3f(brightness, brightness, brightness);
			SkullRenderer::render(*skull, level->getData(skull->x, skull->y, skull->z), skull->x - EntityRenderDispatcher::xOff,
				skull->y - EntityRenderDispatcher::yOff, skull->z - EntityRenderDispatcher::zOff, mc.textures);
			glColor3f(1.0f, 1.0f, 1.0f);
		}

		if (auto ender = std::dynamic_pointer_cast<EnderChestTileEntity>(tileEntity))
		{
			float brightness = level->getBrightness(ender->x, ender->y, ender->z);
			glColor3f(brightness, brightness, brightness);
			ChestRenderer::renderEnder(ender.get(), level->getData(ender->x, ender->y, ender->z), ender->x - EntityRenderDispatcher::xOff,
				ender->y - EntityRenderDispatcher::yOff, ender->z - EntityRenderDispatcher::zOff, a, mc.textures);
			glColor3f(1.0f, 1.0f, 1.0f);
		}

		auto signEntity = std::dynamic_pointer_cast<SignTileEntity>(tileEntity);
		if (signEntity)
		{
			float brightness = level->getBrightness(signEntity->x, signEntity->y, signEntity->z);
			glColor3f(brightness, brightness, brightness);
			SignRenderer::renderSign(*signEntity, signEntity->x - EntityRenderDispatcher::xOff, signEntity->y - EntityRenderDispatcher::yOff, signEntity->z - EntityRenderDispatcher::zOff, a, *mc.font, mc.textures);
		}

		auto pistonEntity = std::dynamic_pointer_cast<PistonTileEntity>(tileEntity);
		if (pistonEntity && pistonRenderer != nullptr)
		{
			float brightness = level->getBrightness(pistonEntity->x, pistonEntity->y, pistonEntity->z);
			glColor3f(brightness, brightness, brightness);
			pistonRenderer->render(*pistonEntity, pistonEntity->x - EntityRenderDispatcher::xOff, pistonEntity->y - EntityRenderDispatcher::yOff, pistonEntity->z - EntityRenderDispatcher::zOff, a);
		}

		if (auto table = std::dynamic_pointer_cast<EnchantmentTableTileEntity>(tileEntity))
		{
			// 1.0 EnchantingTableRenderer: the book floats and turns over the table
			float brightness = level->getBrightness(table->x, table->y, table->z);
			glColor3f(brightness, brightness, brightness);
			static BookModel book;
			glPushMatrix();
			glTranslatef(static_cast<float>(table->x - EntityRenderDispatcher::xOff) + 0.5f, static_cast<float>(table->y - EntityRenderDispatcher::yOff) + 0.75f, static_cast<float>(table->z - EntityRenderDispatcher::zOff) + 0.5f);
			float t = table->time + a;
			glTranslatef(0.0f, 0.1f + Mth::sin(t * 0.1f) * 0.01f, 0.0f);
			float d = table->rot - table->oRot;
			while (d >= Mth::PI)
				d -= Mth::PI * 2.0f;
			while (d < -Mth::PI)
				d += Mth::PI * 2.0f;
			float r = table->oRot + d * a;
			glRotatef(-r * 180.0f / Mth::PI, 0.0f, 1.0f, 0.0f);
			glRotatef(80.0f, 0.0f, 0.0f, 1.0f);
			glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/item/book.png"));
			float f1 = table->oFlip + (table->flip - table->oFlip) * a + 0.25f;
			float f2 = table->oFlip + (table->flip - table->oFlip) * a + 0.75f;
			f1 = (f1 - static_cast<float>(Mth::floor(f1))) * 1.6f - 0.3f;
			f2 = (f2 - static_cast<float>(Mth::floor(f2))) * 1.6f - 0.3f;
			f1 = f1 < 0.0f ? 0.0f : (f1 > 1.0f ? 1.0f : f1);
			f2 = f2 < 0.0f ? 0.0f : (f2 > 1.0f ? 1.0f : f2);
			float o = table->oOpen + (table->open - table->oOpen) * a;
			glEnable(GL_CULL_FACE);
			book.render(t, f1, f2, o, 0.0625f);
			glPopMatrix();
		}

		if (std::dynamic_pointer_cast<EndPortalTileEntity>(tileEntity) != nullptr)
			renderEndPortal(tileEntity->x - EntityRenderDispatcher::xOff, tileEntity->y - EntityRenderDispatcher::yOff, tileEntity->z - EntityRenderDispatcher::zOff);

		auto spawnerEntity = std::dynamic_pointer_cast<MobSpawnerTileEntity>(tileEntity);
		if (spawnerEntity && level != nullptr)
		{
			auto it = spawnerRenderMobs.find(spawnerEntity->getEntityId());
			if (it == spawnerRenderMobs.end())
				it = spawnerRenderMobs.emplace(spawnerEntity->getEntityId(), EntityIO::newEntity(spawnerEntity->getEntityId(), *level)).first;
			auto &displayMob = it->second;
			if (displayMob != nullptr)
			{
				float brightness = level->getBrightness(spawnerEntity->x, spawnerEntity->y, spawnerEntity->z);
				glColor3f(brightness, brightness, brightness);
				glPushMatrix();
				glTranslatef(
					static_cast<float>(spawnerEntity->x - EntityRenderDispatcher::xOff) + 0.5f,
					static_cast<float>(spawnerEntity->y - EntityRenderDispatcher::yOff),
					static_cast<float>(spawnerEntity->z - EntityRenderDispatcher::zOff) + 0.5f);
				float s = 7.0f / 16.0f;
				glTranslatef(0.0f, 0.4f, 0.0f);
				glRotatef(static_cast<float>(spawnerEntity->oSpin + (spawnerEntity->spin - spawnerEntity->oSpin) * a) * 10.0f, 0.0f, 1.0f, 0.0f);
				glRotatef(-30.0f, 1.0f, 0.0f, 0.0f);
				glTranslatef(0.0f, -0.4f, 0.0f);
				glScalef(s, s, s);
				displayMob->moveTo(spawnerEntity->x, spawnerEntity->y, spawnerEntity->z, 0.0f, 0.0f);
				EntityRenderDispatcher::instance.render(*displayMob, 0.0, 0.0, 0.0, 0.0f, a);
				glPopMatrix();
			}
		}
	}
	}

jstring LevelRenderer::gatherStats1()
{
	return u"C: " + String::toString(renderedChunks) + u"/" + String::toString(totalChunks) + u". F: " + String::toString(offscreenChunks) + u", O: " + String::toString(occludedChunks) + u", E: " + String::toString(emptyChunks);
}

jstring LevelRenderer::gatherStats2()
{
	return u"E: " + String::toString(renderedEntities) + u"/" + String::toString(totalEntities) + u". B: " + String::toString(culledEntities) + u", I: " + String::toString(totalEntities - culledEntities - renderedEntities);
}

void LevelRenderer::resortChunks(int_t xc, int_t yc, int_t zc)
{
	xc -= 8;
	yc -= 8;
	zc -= 8;

	xMinChunk = std::numeric_limits<int_t>::max();
	yMinChunk = std::numeric_limits<int_t>::max();
	zMinChunk = std::numeric_limits<int_t>::max();
	xMaxChunk = std::numeric_limits<int_t>::min();
	yMaxChunk = std::numeric_limits<int_t>::min();
	zMaxChunk = std::numeric_limits<int_t>::min();

	int_t s2 = xChunks * 16;
	int_t s1 = s2 / 2;

	for (int_t x = 0; x < xChunks; x++)
	{
		int_t xx = x * 16;
		int_t xOff = xx + s1 - xc;
		if (xOff < 0) xOff -= s2 - 1;

		xOff /= s2;
		xx -= xOff * s2;
		if (xx < xMinChunk) xMinChunk = xx;
		if (xx > xMaxChunk) xMaxChunk = xx;

		for (int_t z = 0; z < zChunks; z++)
		{
			int_t zz = z * 16;
			int_t zOff = zz + s1 - zc;
			if (zOff < 0) zOff -= s2 - 1;

			zOff /= s2;
			zz -= zOff * s2;
			if (zz < zMinChunk) zMinChunk = zz;
			if (zz > zMaxChunk) zMaxChunk = zz;

			for (int_t y = 0; y < yChunks; y++)
			{
				int_t yy = y * 16;

				if (yy < yMinChunk) yMinChunk = yy;
				if (yy > yMaxChunk) yMaxChunk = yy;

				auto &chunk = chunks[(z * yChunks + y) * xChunks + x];
				bool wasDirty = chunk->dirty;
				chunk->setPos(xx, yy, zz);
				if (!wasDirty && chunk->dirty)
					dirtyChunks.push_back(chunk);
			}
		}
	}
}

int_t LevelRenderer::render(Player &player, int_t layer, double alpha)
{
	for (int_t i = 0; i < 10; i++)
	{
		chunkFixOffs = (chunkFixOffs + 1) % chunks.size();
		auto &c = chunks[chunkFixOffs];
		if (c->dirty)
		{
			bool in_dirty = false;
			for (auto &chunk : dirtyChunks)
			{
				if (chunk == c)
				{
					in_dirty = true;
					break;
				}
			}

			if (!in_dirty)
				dirtyChunks.push_back(c);
		}
	}

	if (mc.options.renderRadius() != lastViewDistance)
		allChanged();

	if (layer == 0)
	{
		totalChunks = 0;
		offscreenChunks = 0;
		occludedChunks = 0;
		renderedChunks = 0;
		emptyChunks = 0;
	}

	double xOff = player.xOld + (player.x - player.xOld) * alpha;
	double yOff = player.yOld + (player.y - player.yOld) * alpha;
	double zOff = player.zOld + (player.z - player.zOld) * alpha;
	double xd = player.x - xOld;
	double yd = player.y - yOld;
	double zd = player.z - zOld;
	if ((xd * xd + yd * yd + zd * zd) > (4.0 * 4.0))
	{
		xOld = player.x;
		yOld = player.y;
		zOld = player.z;
		resortChunks(Mth::floor(player.x), Mth::floor(player.y), Mth::floor(player.z));
		std::sort(sortedChunks.begin(), sortedChunks.end(), DistanceChunkSorter(player));
	}

	int_t count = 0;
	int_t totalSortedChunks = static_cast<int_t>(sortedChunks.size());
	if (occlusionCheck && layer == 0 && !mc.options.anaglyph3d)
	{
		int_t from = 0;
		int_t to = std::min<int_t>(16, totalSortedChunks);
		checkQueryResults(from, to);
		for (int_t i = from; i < to; i++)
			sortedChunks[i]->occlusion_visible = true;
		count += renderChunks(from, to, layer, alpha);

		while (to < totalSortedChunks)
		{
			int_t prev = to;
			to = std::min<int_t>(to * 2, totalSortedChunks);

			glDisable(GL_TEXTURE_2D);
			glDisable(GL_LIGHTING);
			glDisable(GL_ALPHA_TEST);
			glDisable(GL_FOG);
			glColorMask(false, false, false, false);
			glDepthMask(false);

			checkQueryResults(prev, to);

			for (int_t i = prev; i < to; i++)
			{
				auto &chunk = sortedChunks[i];
				if (chunk->isEmpty())
				{
					chunk->visible = false;
					continue;
				}
				if (!chunk->visible)
				{
					chunk->occlusion_visible = true;
					continue;
				}
				if (chunk->occlusion_querying)
					continue;

				float dist = std::sqrt(chunk->distanceToSqr(player));
				int_t step = static_cast<int_t>(1.0f + dist / 128.0f);
				if (step < 1)
					step = 1;
				if ((ticks % step) != (i % step))
					continue;

				glBeginQuery(GL_SAMPLES_PASSED, static_cast<GLuint>(chunk->occlusion_id));
				chunk->renderBB();
				glEndQuery(GL_SAMPLES_PASSED);
				chunk->occlusion_querying = true;
			}

			glColorMask(true, true, true, true);
			glDepthMask(true);
			glEnable(GL_TEXTURE_2D);
			glEnable(GL_ALPHA_TEST);
			glEnable(GL_FOG);
			count += renderChunks(prev, to, layer, alpha);
		}
	}
	else
	{
		count += renderChunks(0, totalSortedChunks, layer, alpha);
	}

	return count;
}

void LevelRenderer::checkQueryResults(int_t from, int_t to)
{
	for (int_t i = from; i < to; i++)
	{
		auto &chunk = sortedChunks[i];
		if (!chunk->occlusion_querying)
			continue;

		GLuint available = 0;
		glGetQueryObjectuiv(static_cast<GLuint>(chunk->occlusion_id), GL_QUERY_RESULT_AVAILABLE, &available);
		if (available == 0)
			continue;

		chunk->occlusion_querying = false;
		GLuint result = 0;
		glGetQueryObjectuiv(static_cast<GLuint>(chunk->occlusion_id), GL_QUERY_RESULT, &result);
		chunk->occlusion_visible = result != 0;
	}
}

int_t LevelRenderer::renderChunks(int_t from, int_t to, int_t layer, double alpha)
{
	renderChunksList.clear();

	int_t count = 0;
	for (int_t i = from; i < to; i++)
	{
		if (layer == 0)
		{
			totalChunks++;
			if (sortedChunks[i]->empty[layer])
				emptyChunks++;
			else if (!sortedChunks[i]->visible)
				offscreenChunks++;
			else if (occlusionCheck && !sortedChunks[i]->occlusion_visible)
				occludedChunks++;
			else
				renderedChunks++;
		}

		if (!sortedChunks[i]->empty[layer] && sortedChunks[i]->visible && sortedChunks[i]->occlusion_visible)
		{
			renderChunksList.push_back(sortedChunks[i]);
			count++;
		}
	}

	auto &player = mc.player;

	double xOff = player->xOld + (player->x - player->xOld) * alpha;
	double yOff = player->yOld + (player->y - player->yOld) * alpha;
	double zOff = player->zOld + (player->z - player->zOld) * alpha;

	int_t lists = 0;
	for (auto &l : renderLists)
		l.clear();

	for (int_t i = 0; i < renderChunksList.size(); i++)
	{
		auto &chunk = renderChunksList[i];

		int_t list = -1;
		for (int_t l = 0; l < lists; l++)
		{
			if (renderLists[l].isAt(chunk->xRender, chunk->yRender, chunk->zRender))
				list = l;
		}

		if (list < 0)
		{
			if (lists < static_cast<int_t>(renderLists.size()))
			{
				list = lists++;
				renderLists[list].init(chunk->xRender, chunk->yRender, chunk->zRender, layer, xOff, yOff, zOff);
			}
			else
			{
				list = 0;
			}
		}

		renderLists[list].add(chunk.get());
	}

	renderSameAsLast(layer, alpha);
	return count;
}

void LevelRenderer::renderSameAsLast(int_t layer, double alpha)
{
	for (auto &l : renderLists)
		l.render();
}

void LevelRenderer::tick()
{
	ticks++;
}


void LevelRenderer::renderSky(float alpha)
{
	if (mc.level->dimension->id == 1)
	{
		// 1.0: the End sky is a box of tunnel.png around the camera
		glDisable(GL_FOG);
		glDisable(GL_ALPHA_TEST);
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		Lighting::turnOff();
		glDepthMask(false);
		glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/misc/tunnel.png"));
		Tesselator &t = Tesselator::instance;
		for (int_t i = 0; i < 6; ++i)
		{
			glPushMatrix();
			if (i == 1)
				glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
			if (i == 2)
				glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
			if (i == 3)
				glRotatef(180.0f, 1.0f, 0.0f, 0.0f);
			if (i == 4)
				glRotatef(90.0f, 0.0f, 0.0f, 1.0f);
			if (i == 5)
				glRotatef(-90.0f, 0.0f, 0.0f, 1.0f);
			t.begin();
			t.color(1579032);
			t.vertexUV(-100.0, -100.0, -100.0, 0.0, 0.0);
			t.vertexUV(-100.0, -100.0, 100.0, 0.0, 16.0);
			t.vertexUV(100.0, -100.0, 100.0, 16.0, 16.0);
			t.vertexUV(100.0, -100.0, -100.0, 16.0, 0.0);
			t.end();
			glPopMatrix();
		}
		glDepthMask(true);
		glEnable(GL_TEXTURE_2D);
		glEnable(GL_ALPHA_TEST);
		return;
	}
	if (mc.level->dimension->foggy)
		return;

	glDisable(GL_TEXTURE_2D);


	Vec3 *sc = level->getSkyColor(*mc.player, alpha);
	float sr = static_cast<float>(sc->x);
	float sg = static_cast<float>(sc->y);
	float sb = static_cast<float>(sc->z);
	float xp;
	float yp;
	if (mc.options.anaglyph3d)
	{
		float srr = (sr * 30.0F + sg * 59.0F + sb * 11.0F) / 100.0F;
		xp = (sr * 30.0F + sg * 70.0F) / 100.0F;
		yp = (sr * 30.0F + sb * 70.0F) / 100.0F;
		sr = srr;
		sg = xp;
		sb = yp;
	}

	glColor3f(sr, sg, sb);

	Tesselator &t = Tesselator::instance;

	glDepthMask(false);
	glEnable(GL_FOG);
	glColor3f(sr, sg, sb);

	glCallList(skyList);

	glDisable(GL_FOG);
	glDisable(GL_ALPHA_TEST);


	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	float *c = level->dimension->getSunriseColor(level->getTimeOfDay(alpha), alpha);
	if (c != nullptr)
	{
		glDisable(GL_TEXTURE_2D);
		glShadeModel(GL_SMOOTH);

		glPushMatrix();
		glRotatef(90.0f, 1.0f, 0.0f, 0.0f);
		yp = level->getTimeOfDay(alpha);
		glRotatef(yp > 0.5F ? 180.0f : 0.0f, 0.0f, 0.0f, 1.0f);

		t.begin(GL_TRIANGLE_FAN);
		t.color(c[0], c[1], c[2], c[3]);
		t.vertex(0.0, 100.0, 0.0);
		t.color(c[0], c[1], c[2], 0.0F);

		int steps = 16;
		for (int i = 0; i <= steps; i++)
		{
			float a = i * 3.1415927f * 2.0f / steps;
			float sin = Mth::sin(a);
			float cos = Mth::cos(a);
			t.vertex((sin * 120.0f), (cos * 120.0f), (-cos * 40.0f * c[3]));
		}

		t.end();
		glPopMatrix();
		glShadeModel(GL_FLAT);
	}


	glEnable(GL_TEXTURE_2D);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glPushMatrix();

	xp = 0.0f;
	yp = 0.0f;
	float zp = 0.0f;

	float weatherAlpha = 1.0f - level->getRainStrength(alpha);
	glColor4f(1.0f, 1.0f, 1.0f, weatherAlpha);
	glTranslatef(xp, yp, zp);
	glRotatef(0.0f, 0.0f, 0.0f, 1.0f);
	glRotatef(level->getTimeOfDay(alpha) * 360.0f, 1.0f, 0.0f, 0.0f);

	float ss = 30.0f;

	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/terrain/sun.png"));
	t.begin();
	t.vertexUV(-ss, 100.0, -ss, 0.0, 0.0);
	t.vertexUV(ss, 100.0, -ss, 1.0, 0.0);
	t.vertexUV(ss, 100.0, ss, 1.0, 1.0);
	t.vertexUV(-ss, 100.0, ss, 0.0, 1.0);
	t.end();

	ss = 20.0F;
	glBindTexture(GL_TEXTURE_2D, textures.loadTexture(u"/terrain/moon.png"));
	t.begin();
	t.vertexUV(-ss, -100.0, ss, 1.0, 1.0);
	t.vertexUV(ss, -100.0, ss, 0.0, 1.0);
	t.vertexUV(ss, -100.0, -ss, 0.0, 0.0);
	t.vertexUV(-ss, -100.0, -ss, 1.0, 0.0);
	t.end();

	glDisable(GL_TEXTURE_2D);

	float a = level->getStarBrightness(alpha) * weatherAlpha;
	if (a > 0.0f)
	{
		glColor4f(a, a, a, a);
		glCallList(starList);
	}


	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glEnable(GL_FOG);
	glPopMatrix();

	if (level->dimension->foggy)
		glColor3f(sr * 0.2f + 0.04f, sg * 0.2f + 0.04f, sb * 0.6f + 0.1f);
	else
		glColor3f(sr, sg, sb);
	glDisable(GL_TEXTURE_2D);
	glCallList(darkList);
	glEnable(GL_TEXTURE_2D);

	glDepthMask(true);
}

void LevelRenderer::renderClouds(float alpha)
{
	if (mc.level->dimension->foggy)
		return;

	if (mc.options.fancyGraphics)
	{
		renderAdvancedClouds(alpha);
		return;
	}

	glDisable(GL_CULL_FACE);

	float yOffs = static_cast<float>(mc.player->yOld + (mc.player->y - mc.player->yOld) * alpha);
	int_t s = 32;
	int_t d = 256 / s;

	Tesselator &t = Tesselator::instance;
	glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/environment/clouds.png"));
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	Vec3 *cc = level->getCloudColor(alpha);
	float cr = static_cast<float>(cc->x);
	float cg = static_cast<float>(cc->y);
	float cb = static_cast<float>(cc->z);

	if (mc.options.anaglyph3d)
	{
		float crr = (cr * 30.0f + cg * 59.0f + cb * 11.0f) / 100.0f;
		float cgg = (cr * 30.0f + cg * 70.0f) / 100.0f;
		float cbb = (cr * 30.0f + cb * 70.0f) / 100.0f;
		cr = crr;
		cg = cgg;
		cb = cbb;
	}

	float scale = 1.0f / 2048.0f;

	double xo = mc.player->xo + (mc.player->x - mc.player->xo) * alpha + ((ticks + alpha) * 0.03f);
	double zo = mc.player->zo + (mc.player->z - mc.player->zo) * alpha;
	int_t xOffs = Mth::floor(xo / 2048.0);
	int_t zOffs = Mth::floor(zo / 2048.0);
	xo -= xOffs * 2048;
	zo -= zOffs * 2048;

	float yy = 120.0f - yOffs + 0.33f;
	float uo = static_cast<float>(xo * scale);
	float vo = static_cast<float>(zo * scale);

	t.begin();
	t.color(cr, cg, cb, 0.8f);

	for (int_t xx = -s * d; xx < s * d; xx += s) {
		for (int_t zz = -s * d; zz < s * d; zz += s) {
			t.vertexUV(xx + 0, yy, zz + s, (xx + 0) * scale + uo, (zz + s) * scale + vo);
			t.vertexUV(xx + s, yy, zz + s, (xx + s) * scale + uo, (zz + s) * scale + vo);
			t.vertexUV(xx + s, yy, zz + 0, (xx + s) * scale + uo, (zz + 0) * scale + vo);
			t.vertexUV(xx + 0, yy, zz + 0, (xx + 0) * scale + uo, (zz + 0) * scale + vo);
		}
	}

	t.end();
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
}

void LevelRenderer::renderAdvancedClouds(float alpha)
{
	glDisable(GL_CULL_FACE);

	float yOffs = static_cast<float>(mc.player->yOld + (mc.player->y - mc.player->yOld) * alpha);

	Tesselator &t = Tesselator::instance;
	float ss = 12.0f;
	float h = 4.0f;

	double xo = (mc.player->xo + (mc.player->x - mc.player->xo) * alpha + ((ticks + alpha) * 0.03f)) / ss;
	double zo = (mc.player->zo + (mc.player->z - mc.player->zo) * alpha) / ss + 0.33;

	float yy = 108.0f - yOffs + 0.33f;

	int_t xOffs = Mth::floor(xo / 2048.0);
	int_t zOffs = Mth::floor(zo / 2048.0);

	xo -= xOffs * 2048;
	zo -= zOffs * 2048;

	glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/environment/clouds.png"));
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	Vec3 *cc = level->getCloudColor(alpha);
	float cr = static_cast<float>(cc->x);
	float cg = static_cast<float>(cc->y);
	float cb = static_cast<float>(cc->z);

	if (mc.options.anaglyph3d)
	{
		float crr = (cr * 30.0f + cg * 59.0f + cb * 11.0f) / 100.0f;
		float cgg = (cr * 30.0f + cg * 70.0f) / 100.0f;
		float cbb = (cr * 30.0f + cb * 70.0f) / 100.0f;
		cr = crr;
		cg = cgg;
		cb = cbb;
	}

	float uo = static_cast<float>(xo * 0.0);
	float vo = static_cast<float>(zo * 0.0);
	float scale = 1.0f / 256.0f;

	uo = Mth::floor(xo) * scale;
	vo = Mth::floor(zo) * scale;

	float xoffs = static_cast<float>(xo - Mth::floor(xo));
	float zoffs = static_cast<float>(zo - Mth::floor(zo));

	int_t D = 8;
	int_t radius = 3;
	float e = 1.0f / 1024.0f;

	glScalef(ss, 1.0f, ss);

	for (int_t pass = 0; pass < 2; pass++)
	{
		if (pass == 0)
			glColorMask(false, false, false, false);
		else
			glColorMask(true, true, true, true);

		for (int_t xPos = -radius + 1; xPos <= radius; xPos++)
		{
			for (int_t zPos = -radius + 1; zPos <= radius; zPos++)
			{
				t.begin();
				float xx = static_cast<float>(xPos * D);
				float zz = static_cast<float>(zPos * D);
				float xp = xx - xoffs;
				float zp = zz - zoffs;

				if (yy > -h - 1.0f)
				{
					t.color(cr * 0.7f, cg * 0.7f, cb * 0.7f, 0.8f);
					t.vertexUV((xp + 0.0F), (yy + 0.0F), (zp + D), ((xx + 0.0F) * scale + uo), ((zz + D) * scale + vo));
					t.vertexUV((xp + D), (yy + 0.0F), (zp + D), ((xx + D) * scale + uo), ((zz + D) * scale + vo));
					t.vertexUV((xp + D), (yy + 0.0F), (zp + 0.0F), ((xx + D) * scale + uo), ((zz + 0.0F) * scale + vo));
					t.vertexUV((xp + 0.0F), (yy + 0.0F), (zp + 0.0F), ((xx + 0.0F) * scale + uo), ((zz + 0.0F) * scale + vo));
				}

				if (yy <= h + 1.0F)
				{
					t.color(cr, cg, cb, 0.8F);
					t.normal(0.0F, 1.0F, 0.0F);
					t.vertexUV((xp + 0.0F), (yy + h - e), (zp + D), ((xx + 0.0F) * scale + uo), ((zz + D) * scale + vo));
					t.vertexUV((xp + D), (yy + h - e), (zp + D), ((xx + D) * scale + uo), ((zz + D) * scale + vo));
					t.vertexUV((xp + D), (yy + h - e), (zp + 0.0F), ((xx + D) * scale + uo), ((zz + 0.0F) * scale + vo));
					t.vertexUV((xp + 0.0F), (yy + h - e), (zp + 0.0F), ((xx + 0.0F) * scale + uo), ((zz + 0.0F) * scale + vo));
				}

				t.color(cr * 0.9F, cg * 0.9F, cb * 0.9F, 0.8F);

				if (xPos > -1)
				{
					t.normal(-1.0F, 0.0F, 0.0F);

					for (int_t i = 0; i < D; i++)
					{
						t.vertexUV((xp + i + 0.0F), (yy + 0.0F), (zp + D), ((xx + i + 0.5F) * scale + uo), ((zz + D) * scale + vo));
						t.vertexUV((xp + i + 0.0F), (yy + h), (zp + D), ((xx + i + 0.5F) * scale + uo), ((zz + D) * scale + vo));
						t.vertexUV((xp + i + 0.0F), (yy + h), (zp + 0.0F), ((xx + i + 0.5F) * scale + uo), ((zz + 0.0F) * scale + vo));
						t.vertexUV((xp + i + 0.0F), (yy + 0.0F), (zp + 0.0F), ((xx + i + 0.5F) * scale + uo), ((zz + 0.0F) * scale + vo));
					}
				}

				if (xPos <= 1)
				{
					t.normal(1.0F, 0.0F, 0.0F);

					for (int_t i = 0; i < D; i++)
					{
						t.vertexUV((xp + i + 1.0F - e), (yy + 0.0F), (zp + D), ((xx + i + 0.5F) * scale + uo), ((zz + D) * scale + vo));
						t.vertexUV((xp + i + 1.0F - e), (yy + h), (zp + D), ((xx + i + 0.5F) * scale + uo), ((zz + D) * scale + vo));
						t.vertexUV((xp + i + 1.0F - e), (yy + h), (zp + 0.0F), ((xx + i + 0.5F) * scale + uo), ((zz + 0.0F) * scale + vo));
						t.vertexUV((xp + i + 1.0F - e), (yy + 0.0F), (zp + 0.0F), ((xx + i + 0.5F) * scale + uo), ((zz + 0.0F) * scale + vo));
					}
				}

				t.color(cr * 0.8F, cg * 0.8F, cb * 0.8F, 0.8F);
				if (zPos > -1)
				{
					t.normal(0.0F, 0.0F, -1.0F);

					for (int_t i = 0; i < D; i++)
					{
						t.vertexUV((xp + 0.0F), (yy + h), (zp + i + 0.0F), ((xx + 0.0F) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + D), (yy + h), (zp + i + 0.0F), ((xx + D) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + D), (yy + 0.0F), (zp + i + 0.0F), ((xx + D) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + 0.0F), (yy + 0.0F), (zp + i + 0.0F), ((xx + 0.0F) * scale + uo), ((zz + i + 0.5F) * scale + vo));
					}
				}

				if (zPos <= 1)
				{
					t.normal(0.0F, 0.0F, 1.0F);

					for (int_t i = 0; i < D; i++)
					{
						t.vertexUV((xp + 0.0F), (yy + h), (zp + i + 1.0F - e), ((xx + 0.0F) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + D), (yy + h), (zp + i + 1.0F - e), ((xx + D) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + D), (yy + 0.0F), (zp + i + 1.0F - e), ((xx + D) * scale + uo), ((zz + i + 0.5F) * scale + vo));
						t.vertexUV((xp + 0.0F), (yy + 0.0F), (zp + i + 1.0F - e), ((xx + 0.0F) * scale + uo), ((zz + i + 0.5F) * scale + vo));
					}
				}

				t.end();
			}
		}
	}

	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glDisable(GL_BLEND);
	glEnable(GL_CULL_FACE);
}

bool LevelRenderer::updateDirtyChunks(Player &player, bool force)
{
	bool slow = false;
	if (slow)
	{
		std::sort(dirtyChunks.begin(), dirtyChunks.end(), DirtyChunkSorter(player));

		int_t s = static_cast<int_t>(dirtyChunks.size()) - 1;
		int_t amount = static_cast<int_t>(dirtyChunks.size());

		for (int_t i = 0; i < amount; i++)
		{
			std::shared_ptr<Chunk> chunk = dirtyChunks[s - i];
			if (!force)
			{
				if (chunk->distanceToSqr(player) > 1024.0f)
				{
					if (chunk->visible)
					{
						if (i >= 3)
							return false;
					}
					else
					{
						if (i >= 1)
							return false;
					}
				}
			}
			else if (!chunk->visible)
			{
				continue;
			}

			chunk->rebuild();
			dirtyChunks.erase(dirtyChunks.begin() + (s - i));
			chunk->dirty = false;
		}

		if (dirtyChunks.empty())
			return true;
		else
			return false;
	}
	else
	{
		DirtyChunkSorter dirtyChunkSorter(player);


		std::array<std::shared_ptr<Chunk>, 2> toAdd = {};
		std::vector<std::shared_ptr<Chunk>> nearChunks;

		int_t pendingChunkSize = static_cast<int_t>(dirtyChunks.size());
		int_t pendingChunkRemoved = 0;

		for (int_t i = 0; i < pendingChunkSize; i++)
		{
			std::shared_ptr<Chunk> chunk = dirtyChunks[i];
			if (!force)
			{
				if (chunk->distanceToSqr(player) > 256.0f)
				{
					int_t index;
					for (index = 0; index < 2 && (toAdd[index] == nullptr || dirtyChunkSorter(toAdd[index], chunk)); index++);
					index--;
					if (index > 0)
					{
						int_t x = index;
						while (--x != 0) toAdd[x - 1] = toAdd[x];
						toAdd[index] = chunk;
					}
					continue;
				}
			}
			else if (!chunk->visible)
			{
				continue;
			}

			pendingChunkRemoved++;
			nearChunks.emplace_back(chunk);
			dirtyChunks[i] = nullptr;
			continue;
		}

		if (!nearChunks.empty())
		{
			if (nearChunks.size() > 1)
				std::sort(nearChunks.begin(), nearChunks.end(), dirtyChunkSorter);
			for (int_t i = static_cast<int_t>(nearChunks.size()) - 1; i >= 0; i--)
			{
				std::shared_ptr<Chunk> chunk = nearChunks[i];
				chunk->rebuild();
				chunk->dirty = false;
			}
		}

		int_t secondaryRemoved = 0;
		for (int_t j = 1; j >= 0; j--)
		{
			std::shared_ptr<Chunk> chunk = toAdd[j];
			if (chunk != nullptr)
			{
				if (!chunk->visible && j != 1)
				{
					toAdd[j] = nullptr;
					toAdd[0] = nullptr;
					break;
				}
				toAdd[j]->rebuild();
				toAdd[j]->dirty = false;
				secondaryRemoved++;
			}
		}

		int_t cursor = 0;
		int_t target = 0;
		int_t arraySize = static_cast<int_t>(dirtyChunks.size());
		while (cursor != arraySize)
		{
			std::shared_ptr<Chunk> chunk = dirtyChunks[cursor];
			if (chunk != nullptr && chunk != toAdd[0] && chunk != toAdd[1])
			{
				if (target != cursor)
					dirtyChunks[target] = chunk;
				target++;
			}
			cursor++;
		}
		while (--cursor >= target)
			dirtyChunks.erase(dirtyChunks.begin() + cursor);

		return pendingChunkSize == (pendingChunkRemoved + secondaryRemoved);
	}
}

void LevelRenderer::renderHit(Player &player, HitResult &h, int_t mode, ItemInstance *inventoryItem, float a)
{
	Tesselator &t = Tesselator::instance;
	glEnable(GL_BLEND);
	glEnable(GL_ALPHA_TEST);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);
	glColor4f(1.0F, 1.0F, 1.0F, (Mth::sin(System::currentTimeMillis() / 100.0f) * 0.2f + 0.4f) * 0.5f);

	if (mode == 0)
	{
		if (destroyProgress > 0.0f)
		{
			glBlendFunc(GL_DST_COLOR, GL_SRC_COLOR);
			int_t id = textures.loadTexture(u"/terrain.png");
			glBindTexture(GL_TEXTURE_2D, id);
			glColor4f(1.0f, 1.0f, 1.0f, 0.5f);

			glPushMatrix();

			int_t tileId = level->getTile(h.x, h.y, h.z);
			Tile *tile = (tileId > 0) ? Tile::tiles[tileId] : nullptr;
			glDisable(GL_ALPHA_TEST);
			glPolygonOffset(-3.0f, -3.0f);
			glEnable(GL_POLYGON_OFFSET_FILL);

			double xo = player.xOld + (player.x - player.xOld) * a;
			double yo = player.yOld + (player.y - player.yOld) * a;
			double zo = player.zOld + (player.z - player.zOld) * a;

			if (tile == nullptr)
				tile = reinterpret_cast<Tile*>(&Tile::rock);

			glEnable(GL_ALPHA_TEST);
			t.begin();

			t.offset(-xo, -yo, -zo);
			t.noColor();

			tileRenderer->tesselateInWorld(*tile, h.x, h.y, h.z, 240 + static_cast<int_t>(destroyProgress * 10.0f));
			t.end();
			t.offset(0.0, 0.0, 0.0);
			glDisable(GL_ALPHA_TEST);

			glPolygonOffset(0.0f, 0.0f);
			glDisable(GL_POLYGON_OFFSET_FILL);
			glEnable(GL_ALPHA_TEST);
			glDepthMask(true);

			glPopMatrix();
		}
	}

	glDisable(GL_BLEND);
	glDisable(GL_ALPHA_TEST);
}

void LevelRenderer::renderHitOutline(Player &player, HitResult &h, int_t mode, ItemInstance *inventoryItem, float a)
{
	if (mode == 0 && h.type == HitResult::Type::TILE)
	{
		glEnable(GL_BLEND);
		glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		glColor4f(0.0f, 0.0f, 0.0f, 0.4f);
		glLineWidth(2.0f);
		glDisable(GL_TEXTURE_2D);
		glDepthMask(false);

		float ss = 0.002F;
		int tileId = level->getTile(h.x, h.y, h.z);
		if (tileId > 0)
		{
			Tile::tiles[tileId]->updateShape(*level, h.x, h.y, h.z);
			double xo = player.xOld + (player.x - player.xOld) * a;
			double yo = player.yOld + (player.y - player.yOld) * a;
			double zo = player.zOld + (player.z - player.zOld) * a;
			render(*Tile::tiles[tileId]->getTileAABB(*level, h.x, h.y, h.z)->grow(ss, ss, ss)->cloneMove(-xo, -yo, -zo));
		}

		glDepthMask(true);
		glEnable(GL_TEXTURE_2D);
		glDisable(GL_BLEND);
	}
}

void LevelRenderer::render(AABB &b)
{
	Tesselator &t = Tesselator::instance;
	t.begin(GL_LINE_STRIP);
	t.vertex(b.x0, b.y0, b.z0);
	t.vertex(b.x1, b.y0, b.z0);
	t.vertex(b.x1, b.y0, b.z1);
	t.vertex(b.x0, b.y0, b.z1);
	t.vertex(b.x0, b.y0, b.z0);
	t.end();
	t.begin(GL_LINE_STRIP);
	t.vertex(b.x0, b.y1, b.z0);
	t.vertex(b.x1, b.y1, b.z0);
	t.vertex(b.x1, b.y1, b.z1);
	t.vertex(b.x0, b.y1, b.z1);
	t.vertex(b.x0, b.y1, b.z0);
	t.end();
	t.begin(GL_LINES);
	t.vertex(b.x0, b.y0, b.z0);
	t.vertex(b.x0, b.y1, b.z0);
	t.vertex(b.x1, b.y0, b.z0);
	t.vertex(b.x1, b.y1, b.z0);
	t.vertex(b.x1, b.y0, b.z1);
	t.vertex(b.x1, b.y1, b.z1);
	t.vertex(b.x0, b.y0, b.z1);
	t.vertex(b.x0, b.y1, b.z1);
	t.end();
}

void LevelRenderer::setDirty(int_t x0, int_t y0, int_t z0, int_t x1, int_t y1, int_t z1)
{
	int_t _x0 = Mth::intFloorDiv(x0, 16);
	int_t _y0 = Mth::intFloorDiv(y0, 16);
	int_t _z0 = Mth::intFloorDiv(z0, 16);
	int_t _x1 = Mth::intFloorDiv(x1, 16);
	int_t _y1 = Mth::intFloorDiv(y1, 16);
	int_t _z1 = Mth::intFloorDiv(z1, 16);

	for (int_t x = _x0; x <= _x1; x++)
	{
		int_t xx = x % xChunks;
		if (xx < 0) xx += xChunks;

		for (int_t y = _y0; y <= _y1; y++)
		{
			int_t yy = y % yChunks;
			if (yy < 0) yy += yChunks;

			for (int_t z = _z0; z <= _z1; z++)
			{
				int_t zz = z % zChunks;
				if (zz < 0) zz += zChunks;

				auto &chunk = chunks[(zz * yChunks + yy) * xChunks + xx];
				if (!chunk->dirty)
				{
					dirtyChunks.push_back(chunk);
					chunk->setDirty();
				}
			}
		}
	}
}

void LevelRenderer::tileChanged(int_t x, int_t y, int_t z)
{
	setDirty(x - 1, y - 1, z - 1, x + 1, y + 1, z + 1);
	// сюда же приходит смена освещённости (setBrightness): шейдерам нужен свежий свет сразу
	RayTracer::instance().markDirty(x - 1, z - 1, x + 1, z + 1);
}

void LevelRenderer::setTilesDirty(int_t x0, int_t y0, int_t z0, int_t x1, int_t y1, int_t z1)
{
	setDirty(x0 - 1, y0 - 1, z0 - 1, x1 + 1, y1 + 1, z1 + 1);
	RayTracer::instance().markDirty(x0 - 1, z0 - 1, x1 + 1, z1 + 1);
}

void LevelRenderer::cull(Culler &culler, float a)
{
	for (int_t i = 0; i < chunks.size(); i++)
	{
		auto &c = chunks[i];
		if (!c->isEmpty() && (!c->visible || ((i + cullStep) & 15) == 0))
			c->cull(culler);
	}

	cullStep++;
}

void LevelRenderer::playStreamingMusic(const jstring &name, int_t x, int_t y, int_t z)
{
	if (!name.empty())
		mc.gui.setRecordPlayingMessage(u"C418 - " + name);

	if (name == u"error404")
		mc.horrorActive = true;

	mc.soundEngine.playStreaming(name, (float)x, (float)y, (float)z, 1.0f, 1.0f);
}

void LevelRenderer::playSound(const jstring &name, double x, double y, double z, float volume, float pitch)
{


	float dd = 16.0f;
	if (volume > 1.0f)
		dd *= volume;

	if (mc.player != nullptr && mc.player->distanceToSqr(x, y, z) < (double)(dd * dd))
		mc.soundEngine.play(name, (float)x, (float)y, (float)z, volume, pitch);
}

void LevelRenderer::addFireworksParticle(double x, double y, double z, double xa, double ya, double za, const CompoundTag *fireworks)
{
	if (level == nullptr)
		return;
	mc.particleEngine.add(std::make_unique<FireworksParticles::Starter>(*level, x, y, z, xa, ya, za, mc.particleEngine, fireworks));
}

void LevelRenderer::addParticle(const jstring &name, double x, double y, double z, double xa, double ya, double za)
{
	if (mc.player == nullptr || level == nullptr)
		return;

	// these two are visible from far away
	if (name == u"hugeexplosion")
	{
		mc.particleEngine.add(std::make_unique<HugeExplosionParticle>(*level, x, y, z));
		return;
	}
	if (name == u"largeexplode")
	{
		mc.particleEngine.add(std::make_unique<LargeExplosionParticle>(mc.textures, *level, x, y, z, xa));
		return;
	}
	if (name == u"fireworksSpark")
	{
		mc.particleEngine.add(std::make_unique<FireworksParticles::Spark>(*level, x, y, z, xa, ya, za, mc.particleEngine));
		return;
	}

	double dx = mc.player->x - x;
	double dy = mc.player->y - y;
	double dz = mc.player->z - z;
	constexpr double particleDistance = 16.0;
	if (dx * dx + dy * dy + dz * dz > particleDistance * particleDistance)
		return;

	if (name == u"bubble")
		mc.particleEngine.add(std::make_unique<BubbleParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"splash")
		mc.particleEngine.add(std::make_unique<SplashParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"reddust")
		mc.particleEngine.add(std::make_unique<RedDustParticle>(*level, x, y, z));
	else if (name == u"portal")
		mc.particleEngine.add(std::make_unique<PortalParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"note")
		mc.particleEngine.add(std::make_unique<NoteParticle>(*level, x, y, z, xa, 2.0f));
	else if (name == u"smoke")
		mc.particleEngine.add(std::make_unique<SmokeParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"snowshovel")
		mc.particleEngine.add(std::make_unique<SnowShovelParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"largesmoke")
		mc.particleEngine.add(std::make_unique<SmokeParticle>(*level, x, y, z, xa, ya, za, 2.5f));
	else if (name == u"flame")
		mc.particleEngine.add(std::make_unique<FlameParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"lava")
		mc.particleEngine.add(std::make_unique<LavaParticle>(*level, x, y, z));
	else if (name == u"explode")
		mc.particleEngine.add(std::make_unique<ExplodeParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"snowballpoof")
		mc.particleEngine.add(std::make_unique<ItemParticle>(*level, x, y, z, *Items::snowball));
	else if (name == u"slime")
		mc.particleEngine.add(std::make_unique<ItemParticle>(*level, x, y, z, *Items::slimeball));
	else if (name == u"heart")
		mc.particleEngine.add(std::make_unique<HeartParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"angryVillager")
	{
		// 1.5.2: a heart particle with the angry cloud icon
		auto particle = std::make_unique<HeartParticle>(*level, x, y + 0.5, z, xa, ya, za);
		particle->setTex(81);
		particle->setColor(1.0f, 1.0f, 1.0f);
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"happyVillager")
	{
		auto particle = std::make_unique<DepthSuspendParticle>(*level, x, y, z, xa, ya, za);
		particle->setTex(82);
		particle->setColor(1.0f, 1.0f, 1.0f);
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"crit")
		mc.particleEngine.add(std::make_unique<CritParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"magicCrit")
	{
		auto particle = std::make_unique<CritParticle>(*level, x, y, z, xa, ya, za);
		particle->multiplyColor(0.3f, 0.8f, 1.0f);
		particle->setTex(66);
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"suspended")
		mc.particleEngine.add(std::make_unique<SuspendedParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"depthsuspend" || name == u"townaura")
		mc.particleEngine.add(std::make_unique<DepthSuspendParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"enchantmenttable")
		mc.particleEngine.add(std::make_unique<EnchantingParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"cloud")
		mc.particleEngine.add(std::make_unique<CloudParticle>(*level, x, y, z, xa, ya, za));
	else if (name == u"dripWater")
		mc.particleEngine.add(std::make_unique<DripParticle>(*level, x, y, z, false));
	else if (name == u"dripLava")
		mc.particleEngine.add(std::make_unique<DripParticle>(*level, x, y, z, true));
	else if (name == u"instantSpell")
	{
		auto particle = std::make_unique<SpellParticle>(*level, x, y, z, xa, ya, za);
		particle->setBaseTex(144);
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"witchMagic")
	{
		// 1.5.2: purple spell sparks
		auto particle = std::make_unique<SpellParticle>(*level, x, y, z, xa, ya, za);
		particle->setBaseTex(144);
		float br = level->random.nextFloat() * 0.5f + 0.35f;
		particle->setColor(br, 0.0f, br);
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"mobSpellAmbient")
	{
		auto particle = std::make_unique<SpellParticle>(*level, x, y, z, 0.0, 0.0, 0.0);
		particle->setAlpha(0.15f);
		particle->setColor(static_cast<float>(xa), static_cast<float>(ya), static_cast<float>(za));
		mc.particleEngine.add(std::move(particle));
	}
	else if (name == u"spell" || name == u"mobSpell")
	{
		auto particle = std::make_unique<SpellParticle>(*level, x, y, z, name == u"mobSpell" ? 0.0 : xa, name == u"mobSpell" ? 0.0 : ya, name == u"mobSpell" ? 0.0 : za);
		if (name == u"mobSpell")
		{
			particle->setColor(static_cast<float>(xa), static_cast<float>(ya), static_cast<float>(za));
		}
		mc.particleEngine.add(std::move(particle));
	}
	else if (name.rfind(u"tilecrack_", 0) == 0)
	{
		// tilecrack_<tile>_<data>
		int_t tileId = 0;
		int_t data = 0;
		size_t i = 10;
		for (; i < name.size() && name[i] >= u'0' && name[i] <= u'9'; ++i)
			tileId = tileId * 10 + (name[i] - u'0');
		for (++i; i < name.size() && name[i] >= u'0' && name[i] <= u'9'; ++i)
			data = data * 10 + (name[i] - u'0');
		if (tileId > 0 && tileId < static_cast<int_t>(Tile::tiles.size()) && Tile::tiles[tileId] != nullptr)
		{
			auto particle = std::make_unique<TerrainParticle>(*level, x, y, z, xa, ya, za, Tile::tiles[tileId], 0, data);
			particle->tintForData(data);
			mc.particleEngine.add(std::move(particle));
		}
	}
	else if (name.rfind(u"iconcrack_", 0) == 0)
	{
		int_t itemId = 0;
		for (size_t i = 10; i < name.size() && name[i] >= u'0' && name[i] <= u'9'; ++i)
			itemId = itemId * 10 + (name[i] - u'0');
		if (itemId > 0 && itemId < static_cast<int_t>(Item::items.size()) && Item::items[itemId] != nullptr)
			mc.particleEngine.add(std::make_unique<ItemParticle>(*level, x, y, z, xa, ya, za, *Item::items[itemId]));
	}
}

void LevelRenderer::playMusic(const jstring &name, double x, double y, double z, float songOffset)
{

}

void LevelRenderer::entityAdded(std::shared_ptr<Entity> entity)
{
	entity->prepareCustomTextures();
	if (!entity->customTextureUrl.empty())
		textures.obtainHttpTexture(entity->customTextureUrl);
	if (!entity->customTextureUrl2.empty())
		textures.obtainHttpTexture(entity->customTextureUrl2);
}

void LevelRenderer::entityRemoved(std::shared_ptr<Entity> entity)
{
	if (!entity->customTextureUrl.empty())
		textures.removeHttpTexture(entity->customTextureUrl);
	if (!entity->customTextureUrl2.empty())
		textures.removeHttpTexture(entity->customTextureUrl2);
}

void LevelRenderer::skyColorChanged()
{
	for (auto &i : chunks)
	{
		if (i->skyLit && !i->dirty)
		{
			dirtyChunks.push_back(i);
			i->setDirty();
		}
	}
}

void LevelRenderer::tileEntityChanged(int_t x, int_t y, int_t z, std::shared_ptr<TileEntity> tileEntity)
{
	(void)tileEntity;
	setDirty(x, y, z, x, y, z);
}

void LevelRenderer::levelEvent(Player *player, int_t event, int_t x, int_t y, int_t z, int_t data)
{
	(void)player;
	Random &random = level->random;
	switch (event)
	{
	case 1000:
		level->playSoundEffect(x, y, z, u"random.click", 1.0f, 1.0f);
		break;
	case 1001:
		level->playSoundEffect(x, y, z, u"random.click", 1.0f, 1.2f);
		break;
	case 1002:
		level->playSoundEffect(x, y, z, u"random.bow", 1.0f, 1.2f);
		break;
	case 1003:
		if (Math::random() < 0.5)
			level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.door_open", 1.0f, level->random.nextFloat() * 0.1f + 0.9f);
		else
			level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.door_close", 1.0f, level->random.nextFloat() * 0.1f + 0.9f);
		break;
	case 1004:
		level->playSoundEffect(static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f, static_cast<float>(z) + 0.5f,
			u"random.fizz", 0.5f, 2.6f + (random.nextFloat() - random.nextFloat()) * 0.8f);
		break;
	case 1005:
	{
		RecordItem *record = nullptr;
		if (data >= 0 && data < static_cast<int_t>(Item::items.size()))
			record = dynamic_cast<RecordItem *>(Item::items[data]);
		level->playRecord(record == nullptr ? jstring() : record->getRecordName(), x, y, z);
		break;
	}
	case 1010:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.wood", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1011:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.metal", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1012:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.woodbreak", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1014:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.wither.shoot", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1015:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.bat.takeoff", 0.05f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1016:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.infect", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1017:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.zombie.unfect", 2.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1020:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.anvil_break", 1.0f, level->random.nextFloat() * 0.1f + 0.9f);
		break;
	case 1021:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.anvil_use", 1.0f, level->random.nextFloat() * 0.1f + 0.9f);
		break;
	case 1022:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.anvil_land", 0.3f, level->random.nextFloat() * 0.1f + 0.9f);
		break;
	case 2002:
	{
		// 1.0: splash potion breaks
		double ex = x, ey = y, ez = z;
		jstring crack = u"iconcrack_" + String::toString(Items::potion->getShiftedIndex());
		for (int_t i = 0; i < 8; i++)
			addParticle(crack, ex, ey, ez, random.nextGaussian() * 0.15, random.nextDouble() * 0.2, random.nextGaussian() * 0.15);
		int_t col = Items::potion->getColor(data);
		float cr = ((col >> 16) & 255) / 255.0f, cg = ((col >> 8) & 255) / 255.0f, cb = (col & 255) / 255.0f;
		bool instant = static_cast<const PotionItem *>(Items::potion)->hasInstantenousEffects(data);
		for (int_t i = 0; i < 100; i++)
		{
			double dist = random.nextDouble() * 4.0;
			double angle = random.nextDouble() * 3.141592653589793 * 2.0;
			double xa = std::cos(angle) * dist;
			double ya = 0.01 + random.nextDouble() * 0.5;
			double za = std::sin(angle) * dist;
			if (mc.player != nullptr)
			{
				double dx = mc.player->x - ex, dy = mc.player->y - ey, dz = mc.player->z - ez;
				if (dx * dx + dy * dy + dz * dz > 16.0 * 16.0)
					continue;
			}
			auto particle = std::make_unique<SpellParticle>(*level, ex + xa * 0.1, ey + 0.3, ez + za * 0.1, xa, ya, za);
			if (instant)
				particle->setBaseTex(144);
			float k = 0.75f + random.nextFloat() * 0.25f;
			particle->setColor(cr * k, cg * k, cb * k);
			particle->setPower(static_cast<float>(dist));
			mc.particleEngine.add(std::move(particle));
		}
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"random.glass", 1.0f, level->random.nextFloat() * 0.1f + 0.9f);
		break;
	}
	case 2003:
	{
		double ex = x + 0.5;
		double ey = y;
		double ez = z + 0.5;
		jstring crack = u"iconcrack_" + String::toString(Items::eyeOfEnder->getShiftedIndex());
		for (int_t i = 0; i < 8; i++)
			addParticle(crack, ex, ey, ez, random.nextGaussian() * 0.15, random.nextDouble() * 0.2, random.nextGaussian() * 0.15);
		for (double t = 0.0; t < 3.141592653589793 * 2; t += 3.141592653589793 / 20)
		{
			addParticle(u"portal", ex + std::cos(t) * 5.0, ey - 0.4, ez + std::sin(t) * 5.0, std::cos(t) * -5.0, 0.0, std::sin(t) * -5.0);
			addParticle(u"portal", ex + std::cos(t) * 5.0, ey - 0.4, ez + std::sin(t) * 5.0, std::cos(t) * -7.0, 0.0, std::sin(t) * -7.0);
		}
		break;
	}
	case 1007:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.ghast.charge", 10.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1008:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.ghast.fireball", 10.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 1009:
		level->playSoundEffect(x + 0.5, y + 0.5, z + 0.5, u"mob.ghast.fireball", 1.0f, (random.nextFloat() - random.nextFloat()) * 0.2f + 1.0f);
		break;
	case 2000:
	{
		int_t xDirection = data % 3 - 1;
		int_t zDirection = data / 3 % 3 - 1;
		double particleX = x + xDirection * 0.6 + 0.5;
		double particleY = y + 0.5;
		double particleZ = z + zDirection * 0.6 + 0.5;
		for (int_t i = 0; i < 10; i++)
		{
			double speed = random.nextDouble() * 0.2 + 0.01;
			double px = particleX + xDirection * 0.01 + (random.nextDouble() - 0.5) * zDirection * 0.5;
			double py = particleY + (random.nextDouble() - 0.5) * 0.5;
			double pz = particleZ + zDirection * 0.01 + (random.nextDouble() - 0.5) * xDirection * 0.5;
			double xa = xDirection * speed + random.nextGaussian() * 0.01;
			double ya = -0.03 + random.nextGaussian() * 0.01;
			double za = zDirection * speed + random.nextGaussian() * 0.01;
			addParticle(u"smoke", px, py, pz, xa, ya, za);
		}
		break;
	}
	case 2001:
	{
		int_t tileId = data & 0xff;
		if (tileId > 0)
		{
			Tile *tile = Tile::tiles[tileId];
			StepSound *sound = tile->soundType;
			mc.soundEngine.play(sound->getBreakSound(), static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f,
				static_cast<float>(z) + 0.5f, (sound->getVolume() + 1.0f) / 2.0f, sound->getPitch() * 0.8f);
		}
		mc.particleEngine.destroy(x, y, z, tileId, static_cast<int_t>((static_cast<uint_t>(data) >> 8) & 0xffU));
		break;
	}
	}
}

// 1.0 EndPortalRenderer: sixteen texgen layers of tunnel.png and particlefield.png scrolling over the hole
void LevelRenderer::renderEndPortal(double x, double y, double z)
{
	float camX = static_cast<float>(EntityRenderDispatcher::xOff);
	float camY = static_cast<float>(EntityRenderDispatcher::yOff);
	float camZ = static_cast<float>(EntityRenderDispatcher::zOff);
	// ActiveRenderInfo offset of the eye from the entity; zero in first person
	const float eyeX = 0.0f, eyeY = 0.0f, eyeZ = 0.0f;
	glDisable(GL_LIGHTING);
	Random random(31100LL);
	float surface = 0.75f;
	for (int_t layer = 0; layer < 16; layer++)
	{
		glPushMatrix();
		float depth = static_cast<float>(16 - layer);
		float scale = 0.0625f;
		float brightness = 1.0f / (depth + 1.0f);
		if (layer == 0)
		{
			glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/misc/tunnel.png"));
			brightness = 0.1f;
			depth = 65.0f;
			scale = 0.125f;
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		}
		if (layer == 1)
		{
			glBindTexture(GL_TEXTURE_2D, mc.textures.loadTexture(u"/misc/particlefield.png"));
			glEnable(GL_BLEND);
			glBlendFunc(GL_ONE, GL_ONE);
			scale = 0.5f;
		}
		float top = static_cast<float>(-(y + surface));
		float near = top + eyeY;
		float far = top + depth + eyeY;
		float ratio = near / far;
		ratio = static_cast<float>(y + surface) + ratio;
		glTranslatef(camX, ratio, camZ);
		glTexGeni(GL_S, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
		glTexGeni(GL_T, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
		glTexGeni(GL_R, GL_TEXTURE_GEN_MODE, GL_OBJECT_LINEAR);
		glTexGeni(GL_Q, GL_TEXTURE_GEN_MODE, GL_EYE_LINEAR);
		const float planeS[] = {1.0f, 0.0f, 0.0f, 0.0f};
		const float planeT[] = {0.0f, 0.0f, 1.0f, 0.0f};
		const float planeR[] = {0.0f, 0.0f, 0.0f, 1.0f};
		const float planeQ[] = {0.0f, 1.0f, 0.0f, 0.0f};
		glTexGenfv(GL_S, GL_OBJECT_PLANE, planeS);
		glTexGenfv(GL_T, GL_OBJECT_PLANE, planeT);
		glTexGenfv(GL_R, GL_OBJECT_PLANE, planeR);
		glTexGenfv(GL_Q, GL_EYE_PLANE, planeQ);
		glEnable(GL_TEXTURE_GEN_S);
		glEnable(GL_TEXTURE_GEN_T);
		glEnable(GL_TEXTURE_GEN_R);
		glEnable(GL_TEXTURE_GEN_Q);
		glPopMatrix();
		glMatrixMode(GL_TEXTURE);
		glPushMatrix();
		glLoadIdentity();
		glTranslatef(0.0f, static_cast<float>(System::currentTimeMillis() % 700000LL) / 700000.0f, 0.0f);
		glScalef(scale, scale, scale);
		glTranslatef(0.5f, 0.5f, 0.0f);
		glRotatef(static_cast<float>(layer * layer * 4321 + layer * 9) * 2.0f, 0.0f, 0.0f, 1.0f);
		glTranslatef(-0.5f, -0.5f, 0.0f);
		glTranslatef(-camX, -camZ, -camY);
		near = top + eyeY;
		glTranslatef(eyeX * depth / near, eyeZ * depth / near, -camY);
		Tesselator &t = Tesselator::instance;
		t.begin();
		float r = random.nextFloat() * 0.5f + 0.1f;
		float g = random.nextFloat() * 0.5f + 0.4f;
		float b = random.nextFloat() * 0.5f + 0.5f;
		if (layer == 0)
			r = g = b = 1.0f;
		t.color(r * brightness, g * brightness, b * brightness, 1.0f);
		t.vertex(x, y + surface, z);
		t.vertex(x, y + surface, z + 1.0);
		t.vertex(x + 1.0, y + surface, z + 1.0);
		t.vertex(x + 1.0, y + surface, z);
		t.end();
		glPopMatrix();
		glMatrixMode(GL_MODELVIEW);
	}
	glDisable(GL_BLEND);
	glDisable(GL_TEXTURE_GEN_S);
	glDisable(GL_TEXTURE_GEN_T);
	glDisable(GL_TEXTURE_GEN_R);
	glDisable(GL_TEXTURE_GEN_Q);
	glEnable(GL_LIGHTING);
}
