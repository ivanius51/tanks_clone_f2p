#include "ui/ShapeNode.h"

#include "ui/CocosConvert.h"

namespace game::view::cocos
{

ShapeNode* ShapeNode::create()
{
	auto* const Result = new (std::nothrow) ShapeNode();
	if (Result && Result->init())
	{
		Result->autorelease();
		return Result;
	}
	delete Result;
	return nullptr;
}

void ShapeNode::DrawMesh(const TArray<model::MeshVertex>& InVertices)
{
	const int Count{ static_cast<int>(InVertices.Size()) };
	ensureCapacity(Count);
	for (const model::MeshVertex& Vertex : InVertices)
	{
		// Zero texture coordinates mean a solid inside for the DrawNode shader, as in drawTriangle.
		_buffer[_bufferCount++] = { cocos2d::Vec2(Vertex.Position.X, Vertex.Position.Y), cocos2d::Color4B(ToCocos(Vertex.Tint)), cocos2d::Tex2F(0.0f, 0.0f) };
	}
	_dirty = true;
}

} // namespace game::view::cocos
