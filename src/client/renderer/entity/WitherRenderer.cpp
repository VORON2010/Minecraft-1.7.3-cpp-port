#include "client/renderer/entity/WitherRenderer.h"

#include "client/gui/BossBar.h"
#include "client/locale/Language.h"
#include "client/model/WitherModel.h"
#include "client/renderer/Textures.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "OpenGL.h"
#include "util/Mth.h"
#include "world/entity/boss/Wither.h"
#include "world/entity/projectile/WitherSkull.h"

WitherRenderer::WitherRenderer(EntityRenderDispatcher &dispatcher)
	: MobRenderer(dispatcher, std::make_shared<WitherModel>(), 1.0f)
{
	witherModel = std::static_pointer_cast<WitherModel>(model);
	setArmor(model);
}

void WitherRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	Wither &wither = static_cast<Wither &>(entity);
	BossBar::update(static_cast<float>(wither.getSynchedHealth()) / static_cast<float>(wither.getMaxHealth()),
		Language::getInstance().getElement(u"entity.WitherBoss.name"), true);
	MobRenderer::render(entity, x, y, z, rot, a);
}

void WitherRenderer::prepareModel(Mob &mob, float time, float speed, float a)
{
	MobRenderer::prepareModel(mob, time, speed, a);
	witherModel->prepare(static_cast<Wither &>(mob));
}

void WitherRenderer::scale(Mob &mob, float a)
{
	int_t ticks = static_cast<Wither &>(mob).getInvulnerableTicks();
	if (ticks > 0)
	{
		float s = 2.0f - (static_cast<float>(ticks) - a) / 220.0f * 0.5f;
		glScalef(s, s, s);
	}
	else
		glScalef(2.0f, 2.0f, 2.0f);
}

bool WitherRenderer::prepareArmor(Mob &mob, int_t layer, float a)
{
	Wither &wither = static_cast<Wither &>(mob);
	if (!wither.isPowered())
		return false;
	glDepthMask(GL_TRUE);
	if (layer == 1)
	{
		float time = static_cast<float>(wither.tickCount) + a;
		entityRenderDispatcher.textures->bind(entityRenderDispatcher.textures->loadTexture(u"/armor/witherarmor.png"));
		glMatrixMode(GL_TEXTURE);
		glLoadIdentity();
		glTranslatef(Mth::cos(time * 0.02f) * 3.0f, time * 0.01f, 0.0f);
		glMatrixMode(GL_MODELVIEW);
		glEnable(GL_BLEND);
		float c = 0.5f;
		glColor4f(c, c, c, 1.0f);
		glDisable(GL_LIGHTING);
		glBlendFunc(GL_ONE, GL_ONE);
		glTranslatef(0.0f, -0.01f, 0.0f);
		glScalef(1.1f, 1.1f, 1.1f);
		return true;
	}
	if (layer == 2)
	{
		glMatrixMode(GL_TEXTURE);
		glLoadIdentity();
		glMatrixMode(GL_MODELVIEW);
		glEnable(GL_LIGHTING);
		glDisable(GL_BLEND);
	}
	return false;
}

bool WitherRenderer::prepareArmorOverlay(Mob &mob, int_t layer, float a)
{
	(void)mob;
	(void)layer;
	(void)a;
	return false;
}

WitherSkullRenderer::WitherSkullRenderer(EntityRenderDispatcher &dispatcher) : EntityRenderer(dispatcher)
{
}

void WitherSkullRenderer::render(Entity &entity, double x, double y, double z, float rot, float a)
{
	(void)rot;
	WitherSkull &skull = static_cast<WitherSkull &>(entity);
	glPushMatrix();
	glDisable(GL_CULL_FACE);
	float diff = skull.yRot - skull.yRotO;
	while (diff < -180.0f)
		diff += 360.0f;
	while (diff >= 180.0f)
		diff -= 360.0f;
	float yaw = skull.yRotO + a * diff;
	float pitch = skull.xRotO + (skull.xRot - skull.xRotO) * a;
	glTranslatef(static_cast<float>(x), static_cast<float>(y), static_cast<float>(z));
	glEnable(GL_RESCALE_NORMAL);
	glScalef(-1.0f, -1.0f, 1.0f);
	glEnable(GL_ALPHA_TEST);
	bindTexture(skull.isDangerous() ? u"/mob/wither_invul.png" : u"/mob/wither.png");
	model.render(yaw, pitch, 1.0f / 16.0f);
	glPopMatrix();
}
