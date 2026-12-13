#pragma once

#include "cocos2d.h"

#include "model/base/JsonValue.h"

namespace game::view::cocos
{
/** An [r, g, b] list of a config as the engine's color; black for anything else. */
inline cocos2d::Color3B ToColor3B(const model::JsonValue& InValue)
{
	cocos2d::Color3B Result;
	if (InValue.IsArray() && InValue.GetArray().Size() > 2)
	{
		const model::JsonValue::Array& Parts{ InValue.GetArray() };
		Result.r = static_cast<GLubyte>(Parts[0].AsInt());
		Result.g = static_cast<GLubyte>(Parts[1].AsInt());
		Result.b = static_cast<GLubyte>(Parts[2].AsInt());
	}
	return Result;
}
} // namespace game::view::cocos
