#pragma once

#include <vector>

#include <memory>

#include "world/phys/AABB.h"
#include "world/entity/EntityPos.h"
#include "world/entity/EntityIO.h"

#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "nbt/FloatTag.h"
#include "nbt/DoubleTag.h"

#include "java/Type.h"
#include "java/Random.h"
#include "java/String.h"

#include "network/DataWatcher.h"
#include "util/Memory.h"

class ItemInstance;
class Level;
class Material;
class Player;
class Tile;

class Entity
{
public:
	virtual jstring getEncodeId() const { return u""; }

public:
	static constexpr int_t TOTAL_AIR_SUPPLY = 300;

private:
	static int_t entityCounter;
public:
	int_t entityId = entityCounter++;

	double viewScale = 1.0;
	bool blocksBuilding = false;

	std::shared_ptr<Entity> rider;
	std::shared_ptr<Entity> riding;

	Level &level;

	double xo = 0.0, yo = 0.0, zo = 0.0;
	double x = 0.0, y = 0.0, z = 0.0;
	double xd = 0.0, yd = 0.0, zd = 0.0;

	float yRot = 0.0, xRot = 0.0;
	float yRotO = 0.0, xRotO = 0.0;

	AABB bb = AABB(0.0, 0.0, 0.0, 0.0, 0.0, 0.0);

	bool onGround = false;
	bool horizontalCollision = false;
	bool verticalCollision = false;
	bool collision = false;
	bool hurtMarked = false;
	bool isSprinting = false;
	bool isFlying = false;
	bool slide = true;
	bool removed = false;

	float heightOffset = 0.0f;

	float entityBrightness = 0.0f;

	float bbWidth = 0.6f, bbHeight = 1.8f;

	float walkDistO = 0.0f;
	float walkDist = 0.0f;
	float moveDist = 0.0f;

protected:
	bool makeStepSound = true;
public:
	float fallDistance = 0.0f;
protected:

private:
	int_t nextStep = 1;

public:
	double xOld = 0.0, yOld = 0.0, zOld = 0.0;

	float ySlideOffset = 0.0f;
	float footSize = 0.0f;

	bool noPhysics = false;
	bool noCulling = false;
	bool isInWeb = false;

	float pushthrough = 0.0f;

	bool hovered = false;

protected:
	Random random = Random();

public:
	int_t tickCount = 0;

	int_t flameTime = 1;
	int_t onFire = 0;
	// 1.5.2 setOnFireFor: burn for at least this many seconds
	void setOnFire(int_t seconds) { int_t ticks = seconds * 20; if (onFire < ticks) onFire = ticks; }

protected:
	int_t airCapacity = TOTAL_AIR_SUPPLY;
	bool wasInWater = false;

public:
	int_t invulnerableTime = 0;
	int_t airSupply = TOTAL_AIR_SUPPLY;

private:
	bool firstTick = true;

public:
	jstring customTextureUrl;
	jstring customTextureUrl2;

public:
	bool fireImmune = false;

	virtual bool hurtByFire(int_t dmg) { return hurt(nullptr, dmg); }
	// set while a projectile (arrow) is dealing damage, so targets can react to it (endermen dodge)
	static Entity *damageProjectile;
	// set while fire, falling, explosions or the void deal damage (1.0 DamageSource kinds, 0 = generic)
	static int_t damageKind;

protected:
	DataWatcher dataWatcher;

private:
	static constexpr int_t DATA_SHARED_FLAGS_ID = 0;
	static constexpr int_t FLAG_ONFIRE = 0;
	static constexpr int_t FLAG_SNEAKING = 1;
	static constexpr int_t FLAG_RIDING = 2;
	static constexpr int_t FLAG_INVISIBLE = 5;

	double xRideRotA = 0.0, yRideRotA = 0.0;

public:
	bool inChunk = false;
	int_t xChunk = 0, yChunk = 0, zChunk = 0;

	int_t serverPosX = 0, serverPosY = 0, serverPosZ = 0;

	Entity(Level &level);

	virtual ~Entity() {}

	DataWatcher &getDataWatcher();
	const DataWatcher &getDataWatcher() const;

protected:
	virtual void resetPos();

public:
	void remove();

protected:
	virtual void setSize(float width, float height);
	void setPos(const EntityPos &pos);
	void setRot(float yRot, float xRot);

public:
	void setPos(double x, double y, double z);
	void turn(float yRot, float xRot);
	void interpolateTurn(float yRot, float xRot);

	virtual void tick();
	virtual void baseTick();

protected:
	void lavaHurt();
	virtual void outOfWorld();

public:
	bool isFree(double xd, double yd, double zd, double skin);
	bool isFree(double xd, double yd, double zd);
	virtual void move(double xd, double yd, double zd);

protected:
	void checkFallDamage(double yd, bool onGround);

public:
	virtual AABB *getCollideBox();

protected:
	void burn(int_t a0);

	virtual void causeFallDamage(float distance);

public:
	virtual bool isInWater();
	virtual bool handleWaterMovement();
	bool isWet();
	bool isUnderLiquid(const Material &material);

	virtual float getHeadHeight();

	virtual bool isInLava();
	// 1.5.2 getSafeFallDistance
	virtual int_t getMaxFallDistance() { return 3; }
	virtual void playStepSound(int_t x, int_t y, int_t z, int_t tile);
	Random &getRandom() { return random; }

	void moveRelative(float x, float z, float acc);

	virtual float getBrightness(float a);
	// 1.5.2 Entity.getBlastResistance: how hard a tile is for this entity's own explosion
	virtual float getTileExplosionResistance(Tile &tile, float resistance) { (void)tile; return resistance; }

	void absMoveTo(double x, double y, double z, float yRot, float xRot);
	void moveTo(double x, double y, double z, float yRot, float xRot);

	float distanceTo(const Entity &entity);
	double distanceToSqr(double x, double y, double z);
	double distanceTo(double x, double y, double z);
	double distanceToSqr(const Entity &entity);

	virtual void playerTouch(Player &player);

	void push(Entity &entity);
	virtual void push(double x, double y, double z);

protected:
	void markHurt();

public:
	virtual bool hurt(Entity *source, int_t dmg);

	bool intersects(double x0, double y0, double z0, double x1, double y1, double z1);

	virtual bool isPickable();
	virtual const std::vector<std::shared_ptr<Entity>> &getSubEntities() const { static const std::vector<std::shared_ptr<Entity>> none; return none; }
	// true when this entity is the given one or one of its parts (1.0 Entity.is)
	virtual bool is(const Entity &other) const { return this == &other; }
	virtual bool isPushable();
	virtual bool isShootable();

	virtual void awardKillScore(Entity &source, int_t dmg);

	bool shouldRender(Vec3 &z);
	virtual bool shouldRenderAtSqrDistance(double distance);

	virtual jstring getTexture();

	virtual bool isCreativeModeAllowed();

	bool save(CompoundTag &tag);
	void saveWithoutId(CompoundTag &tag);
	void load(CompoundTag &tag);

protected:
	virtual void readAdditionalSaveData(CompoundTag &tag);
	virtual void addAdditionalSaveData(CompoundTag &tag);

public:
	virtual float getShadowHeightOffs();

	void spawnAtLocation(const ItemInstance &stack, float offset);

	virtual bool isAlive();
	bool isInWall();

	virtual bool interact(Player &player);
	virtual AABB *getCollideAgainstBox(Entity &entity);

	virtual void rideTick();
	virtual void positionRider();
	virtual double getRidingHeight();
	virtual double getRideHeight();

	void ride(std::shared_ptr<Entity> entity);

	virtual void lerpTo(double x, double y, double z, float yRot, float xRot, int_t steps);

	virtual float getPickRadius();
	virtual Vec3 *getLookAngle();

	virtual void handleInsidePortal();
	virtual void lerpMotion(double x, double y, double z);

	virtual void handleEntityEvent(byte_t event);
	virtual void animateHurt();
	virtual void prepareCustomTextures();

	virtual void setEquippedSlot(int_t slot, int_t itemId, int_t auxValue);

	virtual bool isOnFire();
	bool isRiding();
	virtual bool isSneaking();

	void setSneaking(bool sneaking);
	// 1.5.2 Entity.isInvisible: shared flag 5, set from the invisibility effect
	bool isInvisible() { return getSharedFlag(FLAG_INVISIBLE); }
	void setInvisible(bool invisible) { setSharedFlag(FLAG_INVISIBLE, invisible); }

protected:
	bool getSharedFlag(int_t flag);
	void setSharedFlag(int_t flag, bool value);

public:
	virtual void onStruckByLightning(Entity &lightning);
	virtual bool isPlayer() { return false; }
};
