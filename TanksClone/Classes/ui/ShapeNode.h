#pragma once

#include "cocos2d.h"

#include "model/ui/GradientMesh.h"

namespace game::view::cocos
{
/** A DrawNode that also takes triangles with a color per vertex, which the engine's own calls do not offer. */
class ShapeNode : public cocos2d::DrawNode
{
public:
	static ShapeNode* create();

	void DrawMesh(const TArray<model::MeshVertex>& InVertices);
};
} // namespace game::view::cocos
