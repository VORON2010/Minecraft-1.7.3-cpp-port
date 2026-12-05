#include "client/gui/BookEditScreen.h"
#include "world/item/Item.h"

#include "OpenGL.h"
#include "client/Minecraft.h"
#include "lwjgl/Keyboard.h"
#include "nbt/CompoundTag.h"
#include "nbt/ListTag.h"
#include "nbt/StringTag.h"
#include "world/entity/player/Player.h"
#include "world/item/Items.h"
#include "world/item/ItemInstance.h"
#include "world/stats/StatCollector.h"

namespace
{
	// SharedConstants.isValidChatChar
	bool isValidChatChar(char_t chr)
	{
		return chr != u'\u00a7' && chr >= u' ' && chr != 127;
	}

	jstring trimmed(const jstring &text)
	{
		size_t start = 0;
		while (start < text.size() && text[start] <= u' ')
			++start;
		size_t end = text.size();
		while (end > start && text[end - 1] <= u' ')
			--end;
		return text.substr(start, end - start);
	}

	jstring format2(jstring value, const jstring &first, const jstring &second)
	{
		size_t at = value.find(u"%1$s");
		if (at != jstring::npos)
			value.replace(at, 4, first);
		else if ((at = value.find(u"%s")) != jstring::npos)
			value.replace(at, 2, first);
		at = value.find(u"%2$s");
		if (at != jstring::npos)
			value.replace(at, 4, second);
		else if ((at = value.find(u"%s")) != jstring::npos)
			value.replace(at, 2, second);
		return value;
	}

	std::shared_ptr<ListTag> copyPages(const ListTag &source)
	{
		auto copy = std::make_shared<ListTag>();
		for (int_t i = 0; i < source.size(); ++i)
		{
			auto page = std::dynamic_pointer_cast<StringTag>(source.get(i));
			copy->add(std::make_shared<StringTag>(page != nullptr ? page->data : jstring()));
		}
		return copy;
	}
}

void BookEditScreen::BookButton::render(Minecraft &minecraft, int_t xm, int_t ym)
{
	if (!visible)
		return;
	bool hovered = xm >= x && ym >= y && xm < x + w && ym < y + h;
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glBindTexture(GL_TEXTURE_2D, minecraft.textures.loadTexture(u"/gui/book.png"));
	int_t u = hovered ? 23 : 0;
	int_t v = forward ? 192 : 192 + 13;
	blit(x, y, u, v, 23, 13);
}

BookEditScreen::BookEditScreen(Minecraft &minecraft, Player &reader, const ItemInstance &book, bool isUnsigned)
	: Screen(minecraft), reader(reader), unsigned_(isUnsigned)
{
	if (book.otherTag != nullptr && book.otherTag->contains(u"pages"))
	{
		auto stored = book.otherTag->getList(u"pages");
		if (stored != nullptr)
		{
			pages = copyPages(*stored);
			pageCount = pages->size();
			if (pageCount < 1)
				pageCount = 1;
		}
	}
	if (pages == nullptr && unsigned_)
	{
		pages = std::make_shared<ListTag>();
		pages->add(std::make_shared<StringTag>(jstring()));
		pageCount = 1;
	}
}

void BookEditScreen::tick()
{
	Screen::tick();
	++tickCounter;
}

void BookEditScreen::init()
{
	buttons.clear();
	lwjgl::Keyboard::enableRepeatEvents(true);
	if (unsigned_)
	{
		signButton = std::make_shared<Button>(3, width / 2 - 100, 4 + imageHeight, 98, 20, StatCollector::translate(u"book.signButton"));
		doneButton = std::make_shared<Button>(0, width / 2 + 2, 4 + imageHeight, 98, 20, StatCollector::translate(u"gui.done"));
		finalizeButton = std::make_shared<Button>(5, width / 2 - 100, 4 + imageHeight, 98, 20, StatCollector::translate(u"book.finalizeButton"));
		cancelButton = std::make_shared<Button>(4, width / 2 + 2, 4 + imageHeight, 98, 20, StatCollector::translate(u"gui.cancel"));
		buttons.push_back(signButton);
		buttons.push_back(doneButton);
		buttons.push_back(finalizeButton);
		buttons.push_back(cancelButton);
	}
	else
	{
		doneButton = std::make_shared<Button>(0, width / 2 - 100, 4 + imageHeight, 200, 20, StatCollector::translate(u"gui.done"));
		buttons.push_back(doneButton);
	}
	int_t left = (width - imageWidth) / 2;
	int_t top = 2;
	nextPageButton = std::make_shared<BookButton>(1, left + 120, top + 154, true);
	previousPageButton = std::make_shared<BookButton>(2, left + 38, top + 154, false);
	buttons.push_back(nextPageButton);
	buttons.push_back(previousPageButton);
	updateButtons();
}

void BookEditScreen::removed()
{
	lwjgl::Keyboard::enableRepeatEvents(false);
}

void BookEditScreen::updateButtons()
{
	nextPageButton->visible = !signing && (currentPage < pageCount - 1 || unsigned_);
	previousPageButton->visible = !signing && currentPage > 0;
	doneButton->visible = !unsigned_ || !signing;
	if (unsigned_)
	{
		signButton->visible = !signing;
		cancelButton->visible = signing;
		finalizeButton->visible = signing;
		finalizeButton->active = !trimmed(title).empty();
	}
}

// the client half builds the book, the server half (MC|BEdit / MC|BSign) puts it into the held stack
void BookEditScreen::finalizeBook(bool sign)
{
	if (!unsigned_ || !dirty || pages == nullptr)
		return;
	while (pages->size() > 1)
	{
		auto last = std::dynamic_pointer_cast<StringTag>(pages->get(pages->size() - 1));
		if (last != nullptr && !last->data.empty())
			break;
		pages->remove(pages->size() - 1);
	}
	for (int_t i = 0; i < pages->size(); ++i)
	{
		auto page = std::dynamic_pointer_cast<StringTag>(pages->get(i));
		if (page == nullptr || page->data.size() > 256)
			return;
	}
	ItemInstance *held = reader.inventory.getSelected();
	if (held == nullptr || held->isEmpty() || held->itemID != Items::writingBook->getShiftedIndex())
		return;
	jstring bookTitle = trimmed(title);
	if (sign && bookTitle.size() > 16)
		return;
	if (held->otherTag == nullptr)
		held->otherTag = std::make_shared<CompoundTag>();
	else
	{
		// the tag may be shared with copies of the stack
		auto fresh = std::make_shared<CompoundTag>();
		for (const auto &entry : held->otherTag->getTags())
			fresh->put(entry.first, entry.second);
		held->otherTag = fresh;
	}
	held->otherTag->put(u"pages", copyPages(*pages));
	if (sign)
	{
		held->otherTag->putString(u"author", reader.name);
		held->otherTag->putString(u"title", bookTitle);
		held->itemID = Items::writtenBook->getShiftedIndex();
	}
}

void BookEditScreen::close()
{
	minecraft.setScreen(nullptr);
	minecraft.grabMouse();
}

void BookEditScreen::buttonClicked(Button &button)
{
	if (!button.active)
		return;
	if (button.id == 0)
	{
		finalizeBook(false);
		close();
		return;
	}
	if (button.id == 3 && unsigned_)
		signing = true;
	else if (button.id == 1)
	{
		if (currentPage < pageCount - 1)
			++currentPage;
		else if (unsigned_)
		{
			appendNewPage();
			if (currentPage < pageCount - 1)
				++currentPage;
		}
	}
	else if (button.id == 2)
	{
		if (currentPage > 0)
			--currentPage;
	}
	else if (button.id == 5 && signing)
	{
		finalizeBook(true);
		close();
		return;
	}
	else if (button.id == 4 && signing)
		signing = false;
	updateButtons();
}

void BookEditScreen::appendNewPage()
{
	if (pages != nullptr && pages->size() < 50)
	{
		pages->add(std::make_shared<StringTag>(jstring()));
		++pageCount;
		dirty = true;
	}
}

void BookEditScreen::keyPressed(char_t eventCharacter, int_t eventKey)
{
	if (eventKey == lwjgl::Keyboard::KEY_ESCAPE)
	{
		close();
		return;
	}
	if (!unsigned_)
		return;
	if (signing)
		handleTitleKey(eventCharacter, eventKey);
	else
		handleBookKey(eventCharacter, eventKey);
}

void BookEditScreen::handleBookKey(char_t chr, int_t key)
{
	if (chr == 22)
	{
		insertText(getClipboard());
		return;
	}
	if (key == lwjgl::Keyboard::KEY_BACK)
	{
		jstring page = getCurrentPageContent();
		if (!page.empty())
			setPageContent(page.substr(0, page.size() - 1));
		return;
	}
	if (key == lwjgl::Keyboard::KEY_RETURN)
	{
		insertText(u"\n");
		return;
	}
	if (isValidChatChar(chr))
		insertText(jstring(1, chr));
}

void BookEditScreen::handleTitleKey(char_t chr, int_t key)
{
	if (key == lwjgl::Keyboard::KEY_BACK)
	{
		if (!title.empty())
		{
			title.pop_back();
			updateButtons();
		}
		return;
	}
	if (key == lwjgl::Keyboard::KEY_RETURN)
	{
		if (!title.empty())
		{
			finalizeBook(true);
			close();
		}
		return;
	}
	if (title.size() < 16 && isValidChatChar(chr))
	{
		title.push_back(chr);
		updateButtons();
		dirty = true;
	}
}

jstring BookEditScreen::getCurrentPageContent() const
{
	if (pages == nullptr || currentPage < 0 || currentPage >= pages->size())
		return u"";
	auto page = std::dynamic_pointer_cast<StringTag>(pages->get(currentPage));
	return page != nullptr ? page->data : jstring();
}

void BookEditScreen::setPageContent(const jstring &content)
{
	if (pages == nullptr || currentPage < 0 || currentPage >= pages->size())
		return;
	auto page = std::dynamic_pointer_cast<StringTag>(pages->get(currentPage));
	if (page != nullptr)
	{
		page->data = content;
		dirty = true;
	}
}

void BookEditScreen::insertText(const jstring &content)
{
	jstring text = getCurrentPageContent() + content;
	int_t height = font.splitAndGetHeight(text + u"\u00a70_", 118);
	if (height <= 118 && text.size() < 256)
		setPageContent(text);
}

void BookEditScreen::render(int_t xm, int_t ym, float a)
{
	glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
	glBindTexture(GL_TEXTURE_2D, minecraft.textures.loadTexture(u"/gui/book.png"));
	int_t left = (width - imageWidth) / 2;
	int_t top = 2;
	blit(left, top, 0, 0, imageWidth, imageHeight);
	if (signing)
	{
		jstring shownTitle = title;
		if (unsigned_)
			shownTitle += tickCounter / 6 % 2 == 0 ? u"\u00a70_" : u"\u00a77_";
		jstring header = StatCollector::translate(u"book.editTitle");
		font.draw(header, left + 36 + (116 - font.width(header)) / 2, top + 16 + 16, 0);
		font.draw(shownTitle, left + 36 + (116 - font.width(shownTitle)) / 2, top + 48, 0);
		jstring author = StatCollector::translate(u"book.byAuthor", reader.name);
		font.draw(u"\u00a78" + author, left + 36 + (116 - font.width(author)) / 2, top + 48 + 10, 0);
		font.splitAndDraw(StatCollector::translate(u"book.finalizeWarning"), left + 36, top + 80, 116, 0);
	}
	else
	{
		jstring indicator = format2(StatCollector::translate(u"book.pageIndicator"), String::toString(currentPage + 1), String::toString(pageCount));
		jstring page = getCurrentPageContent();
		if (unsigned_)
		{
			if (font.isBidirectional())
				page += u"_";
			else
				page += tickCounter / 6 % 2 == 0 ? u"\u00a70_" : u"\u00a77_";
		}
		font.draw(indicator, left - font.width(indicator) + imageWidth - 44, top + 16, 0);
		font.splitAndDraw(page, left + 36, top + 16 + 16, 116, 0);
	}
	Screen::render(xm, ym, a);
}
