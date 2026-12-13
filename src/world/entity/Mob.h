#pragma once

#include <map>
#include <string>

#include "world/entity/Entity.h"
#include "world/phys/AABB.h"
#include "world/phys/HitResult.h"
#include "world/entity/effect/MobEffect.h"
#include "world/item/ItemInstance.h"

#include "java/Type.h"
#include "java/Math.h"
#include "util/Mth.h"

#include <memory>
#include <vector>

class GoalSelector;
class LookControl;
class MoveControl;
class JumpControl;
class BodyControl;
class PathNavigation;

class Mob : public Entity
{
public:
	virtual jstring getEncodeId() const override { return u"Mob"; }

public:
	static constexpr int_t ATTACK_DURATION = 5;

	int_t invulnerableDuration = 20;

	float timeOffs = 0.0f;

	float rotA = static_cast<float>(Math::random() + 1.0) * 0.01f;
	float yBodyRot = 0.0f;
	float yBodyRotO = 0.0f;
	// 1.5.2 headYaw: the head turns on its own; old-AI mobs keep it equal to yRot
	float yHeadRot = 0.0f;
	float yHeadRotO = 0.0f;

protected:
	float oRun = 0.0f;
	float run = 0.0f;

	float animStep = 0.0f;
	float animStepO = 0.0f;

	bool hasHair = true;

	jstring textureName = u"/mob/char.png";

	bool allowAlpha = true;

	float rotOffs = 0.0f;
	jstring modelName;

	float bobStrength = 1.0f;

	int_t deathScore = 0;

	float renderOffset = 0.0f;

public:
	// 1.5.2 WitherEntity.onSummoned: the boss built from skulls and soul sand
	virtual void onSummoned() {}
	bool interpolateOnly = false;

	float oAttackAnim = 0.0f;
	float attackAnim = 0.0f;

	int_t health = 10;
	int_t lastHealth = 0;

private:
	int_t ambientSoundTime = 0;

public:
	int_t hurtTime = 0, hurtDuration = 0;

	float hurtDir = 0.0f;

	int_t deathTime = 0;
	int_t attackTime = 0;

	float oTilt = 0.0f;
	float tilt = 0.0f;

protected:
	bool dead = false;

public:
	int_t modelNum = -1;

	float animSpeed = static_cast<float>(Math::random() + 0.9 + 0.1);

	float walkAnimSpeedO = 0.0f;
	float walkAnimSpeed = 0.0f;
	float walkAnimPos = 0.0f;

protected:
	int_t lSteps = 0;
	double lx = 0.0, ly = 0.0, lz = 0.0;
	double lyr = 0.0, lxr = 0.0;

private:
	float fallTime = 0.0f;

protected:
	int_t lastHurt = 0;
	int_t noActionTime = 0;

	float xxa = 0.0f, yya = 0.0f;
	float yRotA = 0.0f;

	bool jumping = false;
	float defaultLookAngle = 0.0f;
	float runSpeed = 0.7f;
	float landSpeed = 0.1f;
	float flyingSpeed = 0.02f;

private:
	std::shared_ptr<Entity> lookingAt;
	int_t lookTime = 0;

protected:
	std::map<int_t, MobEffectInstance> activeEffects;
	bool effectsDirty = false;
	bool effectsAmbient = false;
	int_t effectColor = 0;
	bool hurtBypassesArmor = false;

	// b1.8 experience: mobs hit by a player in the last 3 seconds drop orbs on death
	int_t lastHurtByPlayerTime = 0;
	int_t xpReward = 0;
	virtual int_t getExperienceReward() { return xpReward; }
	virtual bool alwaysDropsExperience() { return false; }
	int_t effectDamageSpill = 0;

	void tickEffects();
	virtual void onEffectAdded(const MobEffectInstance &effect) { (void)effect; effectsDirty = true; }
	virtual void onEffectUpdated(const MobEffectInstance &effect) { (void)effect; effectsDirty = true; }
	virtual void onEffectRemoved(const MobEffectInstance &effect) { (void)effect; effectsDirty = true; }
	int_t applyEffectDamageReduction(int_t dmg);

public:
	bool hasEffect(const MobEffect &effect) const;
	const MobEffectInstance *getEffect(const MobEffect &effect) const;
	virtual void addEffect(const MobEffectInstance &effect);
	void removeEffect(int_t id);
	void removeAllEffects();
	const std::map<int_t, MobEffectInstance> &getActiveEffects() const { return activeEffects; }
	virtual bool canBeAffected(const MobEffectInstance &effect);
	virtual bool isUndead() { return false; }
	// looting level of whoever is killing this mob, read by dropDeathLoot
	int_t lootBonus = 0;
	// 1.0 MobType.ARTHROPOD: spiders and silverfish, for Bane of Arthropods
	virtual bool isArthropod() { return false; }
	// 1.0 updateBreathUnderwater
	virtual int_t decreaseAirSupply(int_t air) { return air - 1; }
	bool hurtByMagic(Entity *source, int_t dmg);
	bool hurtByFire(int_t dmg) override;
	virtual float getSpeedModifier();
	// 1.0 isBaby: animals with a negative age
	virtual bool isBaby() { return false; }
	int_t getEffectColor() const { return effectColor; }

	// 1.5.2 goal-based AI (aiEnabled)
	std::unique_ptr<GoalSelector> goalSelector;
	std::unique_ptr<GoalSelector> targetSelector;
	std::unique_ptr<LookControl> lookControl;
	std::unique_ptr<MoveControl> moveControl;
	std::unique_ptr<JumpControl> jumpControl;
	std::unique_ptr<BodyControl> bodyControl;
	std::unique_ptr<PathNavigation> navigation;
	std::vector<Entity *> sensingSeen;
	std::vector<Entity *> sensingUnseen;
	float speed = 0.0f;
	int_t noJumpDelay = 0;
	int_t restrictX = 0, restrictY = 0, restrictZ = 0;
	float restrictRadius = -1.0f;

	virtual void serverAiStep();
	virtual void serverAiMobStep() {}

public:
	Mob(Level &level);
	~Mob() override;

	virtual bool useNewAi() { return false; }
	// 1.5.2 MobEntity.isLuredByCarrotOnStick and eatGrass
	virtual bool canBeControlledByRider() { return false; }
	virtual void ate() {}
	LookControl &getLookControl() { return *lookControl; }
	MoveControl &getMoveControl() { return *moveControl; }
	JumpControl &getJumpControl() { return *jumpControl; }
	PathNavigation &getNavigation() { return *navigation; }
	bool canSeeCached(Entity &entity);
	float getSpeed() const { return speed; }
	void setSpeed(float value) { speed = value; yya = value; }
	void setYya(float value) { yya = value; }
	void setJumping(bool value) { jumping = value; }
	int_t getNoActionTime() const { return noActionTime; }
	int_t getMaxFallDistance() override;

	// 1.5.2 house restriction (villagers stay near the village centre)
	bool isWithinRestriction() { return isWithinRestriction(Mth::floor(x), Mth::floor(y), Mth::floor(z)); }
	bool isWithinRestriction(int_t xx, int_t yy, int_t zz) { return restrictRadius == -1.0f || getRestrictCenterDistanceSqr(xx, yy, zz) < restrictRadius * restrictRadius; }
	void restrictTo(int_t xx, int_t yy, int_t zz, int_t radius) { restrictX = xx; restrictY = yy; restrictZ = zz; restrictRadius = static_cast<float>(radius); }
	float getRestrictCenterDistanceSqr(int_t xx, int_t yy, int_t zz) const
	{
		float dx = static_cast<float>(restrictX - xx), dy = static_cast<float>(restrictY - yy), dz = static_cast<float>(restrictZ - zz);
		return dx * dx + dy * dy + dz * dz;
	}
	int_t getRestrictX() const { return restrictX; }
	int_t getRestrictY() const { return restrictY; }
	int_t getRestrictZ() const { return restrictZ; }
	float getRestrictRadius() const { return restrictRadius; }
	void clearRestriction() { restrictRadius = -1.0f; }
	bool hasRestriction() const { return restrictRadius != -1.0f; }
	// 1.5.2 setEntityVariety (spawn eggs, natural spawns)
	virtual void setEntityVariety() {}

	// 1.5.2 MobEntity: health cap, the goal AI's target and who hit us last
private:
	std::weak_ptr<Mob> attackTargetMob;
	std::weak_ptr<Mob> lastHurtByMob;
	int_t lastHurtByMobTime = 0;
	std::weak_ptr<Mob> lastHurtMob;

public:
	bool handSwinging = false;
	int_t handSwingTicks = 0;

	virtual int_t getMaxHealth() { return 20; }
	std::shared_ptr<Mob> getAttackTarget() const;
	virtual void setAttackTarget(const std::shared_ptr<Mob> &target) { attackTargetMob = target; }
	std::shared_ptr<Mob> getLastHurtByMob() const;
	void setLastHurtByMob(const std::shared_ptr<Mob> &mob);
	// 1.5.2 lastAttackedMob: who this mob hit last (a tamed wolf joins its owner's fight)
	std::shared_ptr<Mob> getLastHurtMob() const { return lastHurtMob.lock(); }
	void setLastHurtMob(const std::shared_ptr<Mob> &mob) { if (mob != nullptr) lastHurtMob = mob; }
	// 1.5.2 tryDamage: the melee goals hit through this
	virtual bool doHurtTarget(Entity &target) { (void)target; return false; }
	// 1.5.2 LivingEntity.pushAway: this mob pushes a neighbour it touches
	virtual void doPush(Entity &entity);
	// 1.5.2 onKill
	virtual void killed(Mob &victim) { (void)victim; }
	// 1.5.2 canExplode(Class): may this mob go after that one
	virtual bool canAttackType(Entity &target) { (void)target; return true; }
	// 1.5.2 swingArm / updateArmSwing
	void swingArm();
	void updateArmSwing();
	bool armSwinging = false;
	int_t armSwingTicks = 0;
	int_t getArmSwingDuration();
	// 1.5.2 dropRareItem: one in forty when a player got the kill
	virtual void dropRareDeathLoot(int_t chance) { (void)chance; }
	// 1.5.2 DamageSource.magic / wither (hurtByMagic sets the first)
	bool hurtIsMagic = false;
	bool hurtByWither(int_t dmg);

protected:
	virtual void defineSynchedData();
	void keepCurrentTarget(int_t ticks) { lookTime = ticks; }

public:
	bool canSee(Entity &entity);

	jstring getTexture() override;

	bool isPickable() override;
	bool isPushable() override;

	virtual float getHeadHeight() override;

	virtual int_t getAmbientSoundInterval();

	virtual void baseTick() override;

	void spawnAnim();

	void playAmbientSound();

	virtual void rideTick() override;

	virtual void lerpTo(double x, double y, double z, float yRot, float xRot, int_t steps) override;

	void superTick();
	virtual void tick() override;

protected:
	virtual void setSize(float width, float height) override;

public:
	virtual void heal(int_t heal);
	virtual bool hurt(Entity *source, int_t dmg) override;
	virtual void animateHurt() override;

protected:
	virtual void actuallyHurt(int_t dmg);

	virtual float getSoundVolume();

	virtual jstring getAmbientSound();
	virtual jstring getHurtSound();
	virtual jstring getDeathSound();

public:
	void knockback(Entity &source, int_t unknown, double x, double z);
	virtual void die(Entity *source);

protected:
	virtual void dropDeathLoot();
	virtual int_t getDeathLoot();

	virtual void causeFallDamage(float distance) override;

public:
	virtual void travel(float x, float z);

	virtual bool onLadder();

	virtual bool isShootable() override;

protected:
	virtual void addAdditionalSaveData(CompoundTag &tag) override;
	virtual void readAdditionalSaveData(CompoundTag &tag) override;

public:
	virtual bool isAlive() override;
	virtual bool isWaterMob();

	virtual void aiStep();

protected:
	virtual void jumpFromGround();

	virtual void updateAi();

	virtual bool canDespawn();
	virtual void checkDespawn();
	virtual void tickDeath();

public:
	virtual int_t getMaxHeadXRot();
	void lookAt(Entity &entity, float yawSpeed, float pitchSpeed);

private:
	float rotlerp(float from, float to, float speed);

public:
	virtual void beforeRemove();

	virtual bool canSpawn();
	virtual float getVoicePitch();

protected:
	virtual void outOfWorld() override;

public:
	float getAttackAnim(float a);
	Vec3 *getPos(float a);
	Vec3 *getLookAngle() override;
	Vec3 *getViewVector(float a);

	HitResult pick(double length, float a);

	virtual int_t getMaxSpawnClusterSize();

	virtual ItemInstance *getCarriedItem();

	// 1.5.2 equipment: 0 the hand, 1 boots, 2 leggings, 3 chestplate, 4 helmet
	ItemInstance *getEquipment(int_t slot);
	ItemInstance *getArmor(int_t slot) { return getEquipment(slot + 1); }
	virtual void setEquipment(int_t slot, const ItemInstance &item);
	void clearEquipment(int_t slot) { equipment[slot] = ItemInstance(); }
	void setDropChance(int_t slot, float chance) { equipmentDropChance[slot] = chance; }
	bool canPickUpLoot() const { return pickUpLoot; }
	void setCanPickUpLoot(bool value) { pickUpLoot = value; }
	bool isPersistenceRequired() const { return persistenceRequired; }
	virtual int_t getArmorValue();
	static int_t getEquipmentSlotForItem(const ItemInstance &item);
	static Item *getArmorItemForSlot(int_t slot, int_t tier);

protected:
	ItemInstance equipment[5];
	float equipmentDropChance[5] = {0.085f, 0.085f, 0.085f, 0.085f, 0.085f};
	bool pickUpLoot = false;
	bool persistenceRequired = false;
	int_t armorDamageSpill = 0;

	void dropEquipment(bool hitByPlayer, int_t looting);
	virtual void populateDefaultEquipmentSlots();
	void populateDefaultEquipmentEnchantments();
	void pickUpNearbyLoot();

public:
	bool hasCurrentTarget() const;
	std::shared_ptr<Entity> getCurrentTarget() const;
	virtual void handleEntityEvent(byte_t event) override;
};
