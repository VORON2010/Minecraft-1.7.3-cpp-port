#include "client/gui/BeaconScreen.h"

#include "OpenGL.h"
#include "client/Lighting.h"
#include "client/Minecraft.h"
#include "client/gamemode/GameMode.h"
#include "client/renderer/entity/EntityRenderDispatcher.h"
#include "client/renderer/entity/ItemRenderer.h"
#include "lwjgl/Keyboard.h"
#include "util/Memory.h"
#include "world/entity/effect/MobEffect.h"
#include "world/entity/player/InventoryPlayer.h"
#include "world/entity/player/Player.h"
#include "world/inventory/BeaconMenu.h"
#include "world/inventory/Slot.h"
#include "world/item/Items.h"
#include "world/item/Item.h"
#include "world/level/tile/entity/BeaconTileEntity.h"
#include "world/stats/StatCollector.h"

void BeaconScreen::BeaconButton::render(Minecraft &minecraft, int_t xm, int_t ym)
{
	if (!visible)
		return;
	glBindTexture(GL_TEXTURE_2D, minecraft.textures.loadTexture(u"/gui/beacon.png"));
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	int_t u = 0;
	if (!active)
		u += w * 2;
	else if (disabled)
		u += w;
	else if (isHovered(xm, ym))
		u += w * 3;
	blit(x, y, u, 219, w, h);
	if (texture != u"/gui/beacon.png")
		glBindTexture(GL_TEXTURE_2D, minecraft.textures.loadTexture(texture));
	blit(x + 2, y + 2, iconU, iconV, 18, 18);
}

BeaconScreen::EffectButton::EffectButton(int_t id, int_t x, int_t y, int_t effectId, int_t effectLevel)
	: BeaconButton(id, x, y, u"/gui/inventory.png", MobEffect::effects[effectId]->getIcon() % 8 * 18, 198 + MobEffect::effects[effectId]->getIcon() / 8 * 18),
	effectId(effectId), effectLevel(effectLevel)
{
}

jstring BeaconScreen::EffectButton::getTooltip() const
{
	jstring name = StatCollector::translate(MobEffect::effects[effectId]->getDescriptionId());
	if (effectLevel >= 3 && effectId != MobEffect::regeneration.id)
		name += u" II";
	return name;
}

jstring BeaconScreen::TextButton::getTooltip() const
{
	return StatCollector::translate(key);
}

BeaconScreen::BeaconScreen(Minecraft &minecraft, std::shared_ptr<BeaconMenu> menu)
	: ContainerScreen(minecraft), menu(std::move(menu)), beacon(this->menu->getBeacon())
{
	passEvents = true;
}

void BeaconScreen::init()
{
	buttons.clear();
	int_t xo = getGuiLeft();
	int_t yo = getGuiTop();
	doneButton = Util::make_shared<TextButton>(-1, xo + 164, yo + 107, 90, 220, u"gui.done");
	buttons.push_back(doneButton);
	buttons.push_back(Util::make_shared<TextButton>(-2, xo + 190, yo + 107, 112, 220, u"gui.cancel"));
	acceptsPayment = true;
	doneButton->active = false;
}

void BeaconScreen::tick()
{
	ContainerScreen::tick();
	int_t xo = getGuiLeft();
	int_t yo = getGuiTop();
	if (acceptsPayment && beacon.getLevels() >= 0)
	{
		acceptsPayment = false;
		for (int_t level = 0; level <= 2; ++level)
		{
			int_t count = BeaconTileEntity::EFFECT_COUNT[level];
			int_t rowWidth = count * 22 + (count - 1) * 2;
			for (int_t i = 0; i < count; ++i)
			{
				int_t effect = BeaconTileEntity::effectsForLevel(level)[i]->id;
				auto button = Util::make_shared<EffectButton>(level << 8 | effect, xo + 76 + i * 24 - rowWidth / 2, yo + 22 + level * 25, effect, level);
				buttons.push_back(button);
				if (level >= beacon.getLevels())
					button->active = false;
				else if (effect == beacon.getPrimaryEffect())
					button->setDisabled(true);
			}
		}
		const int_t level = 3;
		int_t count = BeaconTileEntity::EFFECT_COUNT[level] + 1;
		int_t rowWidth = count * 22 + (count - 1) * 2;
		for (int_t i = 0; i < count - 1; ++i)
		{
			int_t effect = BeaconTileEntity::effectsForLevel(level)[i]->id;
			auto button = Util::make_shared<EffectButton>(level << 8 | effect, xo + 167 + i * 24 - rowWidth / 2, yo + 47, effect, level);
			buttons.push_back(button);
			if (level >= beacon.getLevels())
				button->active = false;
			else if (effect == beacon.getSecondaryEffect())
				button->setDisabled(true);
		}
		if (beacon.getPrimaryEffect() > 0)
		{
			auto button = Util::make_shared<EffectButton>(level << 8 | beacon.getPrimaryEffect(), xo + 167 + (count - 1) * 24 - rowWidth / 2, yo + 47,
				beacon.getPrimaryEffect(), level);
			buttons.push_back(button);
			if (level >= beacon.getLevels())
				button->active = false;
			else if (beacon.getPrimaryEffect() == beacon.getSecondaryEffect())
				button->setDisabled(true);
		}
	}
	doneButton->active = beacon.getStackInSlot(0) != nullptr && beacon.getPrimaryEffect() > 0;
}

void BeaconScreen::buttonClicked(Button &button)
{
	if (button.id == -2)
	{
		minecraft.setScreen(nullptr);
		return;
	}
	if (button.id == -1)
	{
		// the server side of MC|Beacon: the beacon keeps the chosen powers and eats the payment
		if (!minecraft.level->isOnline && menu->getPaymentSlot().hasItem())
		{
			beacon.setPrimaryEffect(beacon.getPrimaryEffect());
			beacon.setSecondaryEffect(beacon.getSecondaryEffect());
			menu->getPaymentSlot().remove(1);
			beacon.onInventoryChanged();
		}
		minecraft.setScreen(nullptr);
		return;
	}
	auto *effectButton = dynamic_cast<EffectButton *>(&button);
	if (effectButton == nullptr || effectButton->isDisabled())
		return;
	int_t effect = button.id & 0xFF;
	int_t level = button.id >> 8;
	if (level < 3)
		beacon.setPrimaryEffect(effect);
	else
		beacon.setSecondaryEffect(effect);
	buttons.clear();
	init();
	tick();
}

int_t BeaconScreen::getSlotAt(int_t x, int_t y) const
{
	int_t relX = x - getGuiLeft();
	int_t relY = y - getGuiTop();
	for (size_t i = 0; i < menu->slots.size(); ++i)
	{
		const Slot &slot = *menu->slots[i];
		if (relX >= slot.x - 1 && relX < slot.x + 17 && relY >= slot.y - 1 && relY < slot.y + 17)
			return static_cast<int_t>(i);
	}
	return -1;
}

void BeaconScreen::render(int_t xm, int_t ym, float a)
{
	(void)a;
	renderBackground();
	if (minecraft.player == nullptr || menu == nullptr)
		return;
	int_t xo = getGuiLeft();
	int_t yo = getGuiTop();
	static ItemRenderer itemRenderer(EntityRenderDispatcher::instance);

	// renderMenuBackground
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	minecraft.textures.bind(minecraft.textures.loadTexture(u"/gui/beacon.png"));
	blit(xo, yo, 0, 0, imageWidth, imageHeight);
	glPushMatrix();
	glRotatef(120.0f, 1.0f, 0.0f, 0.0f);
	Lighting::turnOn();
	glPopMatrix();
	glEnable(GL_RESCALE_NORMAL);
	glEnable(GL_LIGHTING);
	glEnable(GL_DEPTH_TEST);
	glPushMatrix();
	glTranslatef(0.0f, 0.0f, 100.0f);
	const int_t paymentIds[4] = {Items::emerald->getShiftedIndex(), Items::diamond->getShiftedIndex(), Items::ingotGold->getShiftedIndex(), Items::ingotIron->getShiftedIndex()};
	for (int_t i = 0; i < 4; ++i)
	{
		ItemInstance shown(paymentIds[i], 1, 0);
		itemRenderer.renderGuiItem(font, minecraft.textures, shown, xo + 42 + i * 22, yo + 109);
	}
	glPopMatrix();
	Lighting::turnOff();
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);

	for (auto &button : buttons)
		button->render(minecraft, xm, ym);

	int_t relX = xm - xo;
	int_t relY = ym - yo;
	glPushMatrix();
	glTranslatef(static_cast<float>(xo), static_cast<float>(yo), 0.0f);
	glEnable(GL_RESCALE_NORMAL);
	glPushMatrix();
	glRotatef(120.0f, 1.0f, 0.0f, 0.0f);
	Lighting::turnOn();
	glPopMatrix();
	int_t hovered = getSlotAt(xm, ym);
	for (auto &slotPtr : menu->slots)
	{
		ItemInstance *stack = slotPtr->getItem();
		if (stack != nullptr && !stack->isEmpty())
		{
			itemRenderer.renderGuiItem(font, minecraft.textures, *stack, slotPtr->x, slotPtr->y);
			itemRenderer.renderGuiItemDecorations(font, minecraft.textures, *stack, slotPtr->x, slotPtr->y);
		}
	}
	if (hovered >= 0)
	{
		const Slot &slot = *menu->slots[hovered];
		glDisable(GL_LIGHTING);
		glDisable(GL_DEPTH_TEST);
		fillGradient(slot.x, slot.y, slot.x + 16, slot.y + 16, 0x80FFFFFF, 0x80FFFFFF);
		glEnable(GL_LIGHTING);
		glEnable(GL_DEPTH_TEST);
	}
	ItemInstance *carried = minecraft.player->inventory.getCarried();
	if (carried != nullptr && !carried->isEmpty())
	{
		glTranslatef(0.0f, 0.0f, 32.0f);
		itemRenderer.renderGuiItem(font, minecraft.textures, *carried, relX - 8, relY - 8);
		itemRenderer.renderGuiItemDecorations(font, minecraft.textures, *carried, relX - 8, relY - 8);
		glTranslatef(0.0f, 0.0f, -32.0f);
	}
	glDisable(GL_RESCALE_NORMAL);
	Lighting::turnOff();
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);

	// renderLabels
	drawCenteredString(font, StatCollector::translate(u"tile.beacon.primary"), 62, 10, 0xE0E0E0);
	drawCenteredString(font, StatCollector::translate(u"tile.beacon.secondary"), 169, 10, 0xE0E0E0);
	bool tooltipShown = false;
	for (auto &button : buttons)
	{
		auto *beaconButton = dynamic_cast<BeaconButton *>(button.get());
		if (beaconButton != nullptr && beaconButton->visible && beaconButton->isHovered(xm, ym))
		{
			renderTooltip({beaconButton->getTooltip()}, relX + 12, relY - 12);
			tooltipShown = true;
			break;
		}
	}
	if (!tooltipShown && carried == nullptr && hovered >= 0)
	{
		const ItemInstance *stack = menu->slots[hovered]->getItem();
		if (stack != nullptr && !stack->isEmpty())
		{
			auto lines = getTooltipLines(*stack, &minecraft.options);
			if (!lines.empty())
				renderTooltip(lines, relX + 12, relY - 12);
		}
	}
	glEnable(GL_LIGHTING);
	glEnable(GL_DEPTH_TEST);
	glPopMatrix();
	Lighting::turnOff();
	glDisable(GL_LIGHTING);
}

void BeaconScreen::keyPressed(char_t eventCharacter, int_t eventKey)
{
	if (eventKey == lwjgl::Keyboard::KEY_ESCAPE || eventKey == minecraft.options.keyInventory.key)
	{
		minecraft.player->closeContainer();
		minecraft.grabMouse();
		return;
	}
	Screen::keyPressed(eventCharacter, eventKey);
}

void BeaconScreen::mouseClicked(int_t x, int_t y, int_t buttonNum)
{
	if (buttonNum == 0)
	{
		// effect buttons rebuild the list, so walk a copy
		auto current = buttons;
		for (auto &button : current)
			if (button->clicked(minecraft, x, y))
			{
				minecraft.soundEngine.playUI(u"random.click", 1.0f, 1.0f);
				buttonClicked(*button);
				return;
			}
	}
	if (minecraft.player == nullptr || menu == nullptr || (buttonNum != 0 && buttonNum != 1))
		return;
	int_t xo = getGuiLeft();
	int_t yo = getGuiTop();
	bool outside = x < xo || y < yo || x >= xo + imageWidth || y >= yo + imageHeight;
	int_t slot = outside ? -999 : getSlotAt(x, y);
	if (slot == -1)
		return;
	bool shift = slot != -999 && (lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_LSHIFT) || lwjgl::Keyboard::isKeyDown(lwjgl::Keyboard::KEY_RSHIFT));
	minecraft.gameMode->clickContainer(menu->windowId, slot, buttonNum, shift, *minecraft.player);
}

void BeaconScreen::removed()
{
	if (minecraft.player != nullptr && menu != nullptr)
		minecraft.gameMode->closeContainer(menu->windowId, *minecraft.player);
	Screen::removed();
}
