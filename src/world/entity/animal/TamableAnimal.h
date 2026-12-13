#pragma once

#include <memory>

#include "world/entity/animal/Animal.h"

class Goal;

class SitGoal;

// 1.5.2 TameableEntity: byte 16 holds sitting (1) and tamed (4), string 17 the owner's name
class TamableAnimal : public Animal
{
protected:
	SitGoal *sitGoal = nullptr;
	std::unique_ptr<SitGoal> ownedSitGoal;

	// hands the sit goal to the selector, at the place in the list the subclass picks
	std::unique_ptr<Goal> takeSitGoal();

	void spawnTamingParticles(bool success);

public:
	explicit TamableAnimal(Level &level);
	~TamableAnimal() override;

	bool isTame() const;
	void setTame(bool tame);
	bool isSitting() const;
	void setSitting(bool sitting);
	const jstring &getOwnerName() const;
	void setOwnerName(const jstring &name);
	std::shared_ptr<Mob> getOwner();
	SitGoal &getSitGoal() { return *sitGoal; }
	void handleEntityEvent(byte_t event) override;

protected:
	void addAdditionalSaveData(CompoundTag &tag) override;
	void readAdditionalSaveData(CompoundTag &tag) override;
};
