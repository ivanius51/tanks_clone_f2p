#pragma once

#include "model/base/MathTypes.h"
#include "model/render/Gradient.h"
#include "templates/TContainers.h"

// Rounded shapes with per-vertex colors, after Dear ImGui (MIT, third_party/imgui/LICENSE.txt): PathRect and ShadeVertsLinearColorGradient.

namespace game::model
{
struct MeshVertex
{
	Vec2f Position;
	Color Tint;
};

/**
 * The triangles (three vertices each) of a rounded rectangle centred on the origin (Y up), colored by the gradient. The
 * shape is cut at every color stop, so blending between the vertices of a triangle gives exactly the gradient.
 */
TArray<MeshVertex> BuildGradientRect(const Vec2f& InHalf, float InRadius, const Gradient& InGradient);
} // namespace game::model
