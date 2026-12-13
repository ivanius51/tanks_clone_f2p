#pragma once

#include <string>

#include "cocos2d.h"

#include "templates/TFunction.h"

namespace game::view::cocos::widgets
{
/**
 * A one-line text field that runs the keyboard by itself: it opens it on the frame after it is added (the character of the key
 * that asked for it arrives after the key) and ends on Enter or the soft keyboard's Done (keep), Escape or Back (drop), a touch
 * outside (keep) or losing the keyboard (keep). Then it removes itself. A touch on it brings a hidden soft keyboard back.
 */
class TextInput : public cocos2d::Node, public cocos2d::TextFieldDelegate
{
public:
	/** True refuses InInserted after InCurrent. */
	using Filter = TFunction<bool(const std::string& InCurrent, const std::string& InInserted)>;
	/** InText is the field's text; bInKeep false means the player dropped it. */
	using DoneHandler = TFunction<void(bool bInKeep, const std::string& InText)>;

	static TextInput* Create(const std::string& InFieldName, const std::string& InText, const std::string& InFont, float InFontSize, const Filter& InFilter, const DoneHandler& InOnDone);

	/** Ends now; the done handler runs before this returns and the widget is gone after it. */
	void Finish(bool bInKeep);

	void onEnter() override;
	void onExit() override;
	void update(float InDelta) override;
	bool onTextFieldInsertText(cocos2d::TextFieldTTF* InSender, const char* InText, size_t InLength) override;
	bool onTextFieldDetachWithIME(cocos2d::TextFieldTTF* InSender) override;

private:
	bool Setup(const std::string& InFieldName, const std::string& InText, const std::string& InFont, float InFontSize, const Filter& InFilter, const DoneHandler& InOnDone);
	void Open();
	/** Ends on the next frame: the field must not go while it is still handling the input. */
	void Request(bool bInKeep);

	std::string FieldName;
	std::string Initial;
	std::string Font;
	float FontSize{ 0.0f };
	Filter CanRefuse;
	DoneHandler OnDone;
	cocos2d::TextFieldTTF* Field{ nullptr };
	cocos2d::EventListenerTouchOneByOne* Pointer{ nullptr };
	bool bRequested{ false };
	bool bKeepRequested{ true };
	bool bDone{ false };
};
} // namespace game::view::cocos::widgets
