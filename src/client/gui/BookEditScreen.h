#pragma once

#include <memory>

#include "client/gui/Screen.h"
#include "world/item/ItemInstance.h"

class ListTag;
class Player;

// 1.5.2 BookEditScreen: writing and signing a book and quill, reading a written book
class BookEditScreen : public Screen
{
private:
	class BookButton : public Button
	{
		bool forward;

	public:
		BookButton(int_t id, int_t x, int_t y, bool forward) : Button(id, x, y, 23, 13, u""), forward(forward) {}
		void render(Minecraft &minecraft, int_t xm, int_t ym) override;
	};

	Player &reader;
	bool unsigned_;
	bool dirty = false;
	bool signing = false;
	int_t tickCounter = 0;
	int_t imageWidth = 192;
	int_t imageHeight = 192;
	int_t pageCount = 1;
	int_t currentPage = 0;
	std::shared_ptr<ListTag> pages;
	jstring title;
	std::shared_ptr<BookButton> nextPageButton;
	std::shared_ptr<BookButton> previousPageButton;
	std::shared_ptr<Button> doneButton;
	std::shared_ptr<Button> signButton;
	std::shared_ptr<Button> finalizeButton;
	std::shared_ptr<Button> cancelButton;

	void updateButtons();
	void finalizeBook(bool sign);
	void appendNewPage();
	void handleBookKey(char_t chr, int_t key);
	void handleTitleKey(char_t chr, int_t key);
	jstring getCurrentPageContent() const;
	void setPageContent(const jstring &content);
	void insertText(const jstring &content);
	void close();

public:
	BookEditScreen(Minecraft &minecraft, Player &reader, const ItemInstance &book, bool isUnsigned);

	void tick() override;
	void init() override;
	void removed() override;
	void render(int_t xm, int_t ym, float a) override;

protected:
	void buttonClicked(Button &button) override;
	void keyPressed(char_t eventCharacter, int_t eventKey) override;
};
