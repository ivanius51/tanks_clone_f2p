#include "ui/TextInput.h"

#include <new>

namespace game::view::cocos::widgets
{
namespace
{
	// Ahead of the buttons, which swallow their touches.
	constexpr int PointerPriority{ -2 };
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID || CC_TARGET_PLATFORM == CC_PLATFORM_IOS
	// The soft keyboard covers the lower part of the screen: a field below this share of its height moves up to it.
	constexpr float KeyboardClearShare{ 0.75f };
#endif
}

TextInput* TextInput::Create(const std::string& InFieldName, const std::string& InText, const std::string& InFont, const float InFontSize, const Filter& InFilter, const DoneHandler& InOnDone)
{
	TextInput* const Created{ new (std::nothrow) TextInput() };
	if (Created && Created->Setup(InFieldName, InText, InFont, InFontSize, InFilter, InOnDone))
	{
		Created->autorelease();
		return Created;
	}
	delete Created;
	return nullptr;
}

bool TextInput::Setup(const std::string& InFieldName, const std::string& InText, const std::string& InFont, const float InFontSize, const Filter& InFilter, const DoneHandler& InOnDone)
{
	if (!Node::init())
	{
		return false;
	}
	FieldName = InFieldName;
	Initial = InText;
	Font = InFont;
	FontSize = InFontSize;
	CanRefuse = InFilter;
	OnDone = InOnDone;
	return true;
}

void TextInput::onEnter()
{
	Node::onEnter();
	Pointer = cocos2d::EventListenerTouchOneByOne::create();
	Pointer->onTouchBegan = [this](cocos2d::Touch* const InTouch, cocos2d::Event*)
	{
		if (Field && Field->getBoundingBox().containsPoint(convertToNodeSpace(InTouch->getLocation())))
		{
			Field->attachWithIME();
			return false;
		}
		if (Field)
		{
			Request(true);
		}
		return false;
	};
	_eventDispatcher->addEventListenerWithFixedPriority(Pointer, PointerPriority);
	auto Keys{ cocos2d::EventListenerKeyboard::create() };
	Keys->onKeyPressed = [this](const cocos2d::EventKeyboard::KeyCode InCode, cocos2d::Event*)
	{
		if (InCode == cocos2d::EventKeyboard::KeyCode::KEY_ENTER || InCode == cocos2d::EventKeyboard::KeyCode::KEY_KP_ENTER)
		{
			Request(true);
		}
		else if (InCode == cocos2d::EventKeyboard::KeyCode::KEY_ESCAPE)
		{
			Request(false);
		}
	};
	_eventDispatcher->addEventListenerWithSceneGraphPriority(Keys, this);
	scheduleUpdate();
}

void TextInput::onExit()
{
	_eventDispatcher->removeEventListener(Pointer);
	Pointer = nullptr;
	// Removed from outside: the owner still hears of it, so it drops its pointer and keeps what was typed.
	if (!bDone)
	{
		bDone = true;
		const std::string Text{ Field ? Field->getString() : Initial };
		if (Field)
		{
			Field->detachWithIME();
		}
		if (OnDone)
		{
			OnDone(true, Text);
		}
	}
	Node::onExit();
}

void TextInput::Open()
{
	Field = cocos2d::TextFieldTTF::textFieldWithPlaceHolder("", Font, FontSize);
	Field->setName(FieldName);
	Field->setDelegate(this);
	Field->setString(Initial);
	Field->setCursorEnabled(true);
	addChild(Field);
#if CC_TARGET_PLATFORM == CC_PLATFORM_ANDROID || CC_TARGET_PLATFORM == CC_PLATFORM_IOS
	const float Clear{ cocos2d::Director::getInstance()->getVisibleSize().height * KeyboardClearShare };
	const cocos2d::Vec2 World{ convertToWorldSpace(cocos2d::Vec2::ZERO) };
	if (World.y < Clear)
	{
		setPosition(getParent()->convertToNodeSpace(cocos2d::Vec2(World.x, Clear)));
		cocos2d::DrawNode* const Backing{ cocos2d::DrawNode::create() };
		const cocos2d::Vec2 Half(FontSize * 10.0f, FontSize);
		Backing->drawSolidRect(-Half, Half, cocos2d::Color4F(0.0f, 0.0f, 0.0f, 0.9f));
		addChild(Backing, -1);
	}
#endif
	Field->attachWithIME();
}

void TextInput::update(float)
{
	if (bRequested)
	{
		Finish(bKeepRequested);
		return;
	}
	if (!Field)
	{
		Open();
	}
}

void TextInput::Request(const bool bInKeep)
{
	if (bDone || bRequested)
	{
		return;
	}
	bRequested = true;
	bKeepRequested = bInKeep;
}

void TextInput::Finish(const bool bInKeep)
{
	if (bDone)
	{
		return;
	}
	bDone = true;
	// Before the field opens there is nothing typed to keep.
	const std::string Text{ Field ? Field->getString() : Initial };
	if (Field)
	{
		Field->detachWithIME();
	}
	retain();
	autorelease();
	if (OnDone)
	{
		OnDone(bInKeep, Text);
	}
	removeFromParent();
}

bool TextInput::onTextFieldInsertText(cocos2d::TextFieldTTF* const InSender, const char* const InText, const size_t InLength)
{
	const std::string Inserted(InText, InLength);
	// Enter from a soft keyboard (Android's Done too) arrives as a new line.
	if (Inserted == "\n")
	{
		Request(true);
		return true;
	}
	return CanRefuse && CanRefuse(InSender->getString(), Inserted);
}

bool TextInput::onTextFieldDetachWithIME(cocos2d::TextFieldTTF*)
{
	Request(true);
	return false;
}
} // namespace game::view::cocos::widgets
