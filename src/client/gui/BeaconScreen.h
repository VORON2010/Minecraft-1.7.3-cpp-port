#pragma once

#include <memory>

#include "client/gui/Button.h"
#include "client/gui/ContainerScreen.h"

class BeaconMenu;
class BeaconTileEntity;

// 1.5.2 BeaconScreen
class BeaconScreen : public ContainerScreen
{
	// 1.5.2 BeaconScreen$BeaconButtonWidget: 22x22 frame from beacon.png with an 18x18 icon inside
	class BeaconButton : public Button
	{
		jstring texture;
		int_t iconU;
		int_t iconV;
		bool disabled = false;

	public:
		BeaconButton(int_t id, int_t x, int_t y, const jstring &texture, int_t u, int_t v)
			: Button(id, x, y, 22, 22, u""), texture(texture), iconU(u), iconV(v) {}
		void render(Minecraft &minecraft, int_t xm, int_t ym) override;
		bool isDisabled() const { return disabled; }
		void setDisabled(bool value) { disabled = value; }
		bool isHovered(int_t xm, int_t ym) const { return xm >= x && ym >= y && xm < x + w && ym < y + h; }
		virtual jstring getTooltip() const = 0;
	};

	class EffectButton : public BeaconButton
	{
		int_t effectId;
		int_t effectLevel;

	public:
		EffectButton(int_t id, int_t x, int_t y, int_t effectId, int_t effectLevel);
		jstring getTooltip() const override;
	};

	class TextButton : public BeaconButton
	{
		jstring key;

	public:
		TextButton(int_t id, int_t x, int_t y, int_t u, int_t v, const jstring &key)
			: BeaconButton(id, x, y, u"/gui/beacon.png", u, v), key(key) {}
		jstring getTooltip() const override;
	};

	std::shared_ptr<BeaconMenu> menu;
	BeaconTileEntity &beacon;
	std::shared_ptr<BeaconButton> doneButton;
	bool acceptsPayment = false;

	static constexpr int_t imageWidth = 230;
	static constexpr int_t imageHeight = 219;

	int_t getGuiLeft() const { return (width - imageWidth) / 2; }
	int_t getGuiTop() const { return (height - imageHeight) / 2; }
	int_t getSlotAt(int_t x, int_t y) const;

public:
	BeaconScreen(Minecraft &minecraft, std::shared_ptr<BeaconMenu> menu);

	void init() override;
	void tick() override;
	void render(int_t xm, int_t ym, float a) override;
	bool isPauseScreen() override { return false; }
	void removed() override;

protected:
	void buttonClicked(Button &button) override;
	void keyPressed(char_t eventCharacter, int_t eventKey) override;
	void mouseClicked(int_t x, int_t y, int_t buttonNum) override;
};
