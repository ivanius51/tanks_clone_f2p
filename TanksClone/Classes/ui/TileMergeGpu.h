#pragma once

#include <array>
#include <string>

#include "cocos2d.h"

#include "model/tilemerge/TileMergeField.h"
#include "templates/TContainers.h"

namespace game::view::cocos
{
/**
 * The GPU path of the wall merge. The merged shape is not baked into textures: a quad over the whole map is drawn with
 * a fragment shader (ui/TileMergeShaders.h) that reads the field from two small textures, one texel per field cell, so
 * destroying a wall only re-uploads those textures (tens of kilobytes) and costs the CPU nothing, whatever the pixel
 * density. The shader needs highp floats; Create() returns nullptr where it does not compile, and the view then uses a
 * CPU baker.
 */
class TileMergeGpu
{
public:
	static TileMergeGpu* Create(const model::TileMergeSettings& InSettings, unsigned InSeed, int InSubdivision, int InFieldColumns, int InFieldRows, cocos2d::Node* InColorParent);
	~TileMergeGpu();

	/** Milliseconds to draw one full-map frame of the shader into an offscreen target; -1 where the shader does not build. Needs a GL context. */
	static float MeasureFrameMs(const model::TileMergeSettings& InSettings);

	void SetShadowParent(cocos2d::Node* InParent);
	/** Draws the wall parts standing above their tiles into this parent, above the tanks; nothing when walls do not rise. */
	void SetOverhangParent(cocos2d::Node* InParent);
	/** Draws the forest leaf net (settings canopy_texture) into this parent, above the tanks; null or no texture removes it. */
	void SetCanopyParent(cocos2d::Node* InParent);
	/** Where the leaves' shadow falls and how dark it is; takes effect at the next SetCanopyParent. */
	void SetCanopyShadow(const cocos2d::Vec2& InOffset, float InOpacity);
	/** Wall cells (one byte per field cell, row 0 on top) the leaf net stays off, except for a ragged rim. */
	void SetCanopyWalls(const TArray<std::uint8_t>& InWalls);
	void ApplySettings(const model::TileMergeSettings& InSettings);
	/** Copies the field's current values into the cell textures. */
	void Upload(const model::TileMergeField& InField);

private:
	/** One full-map quad with its own shader variant. */
	struct Layer
	{
		cocos2d::GLProgramState* State = nullptr;
		cocos2d::Sprite* Quad = nullptr;
	};

	enum class ELayer
	{
		Color,
		Shadow,
		Overhang,
		Canopy,
		CanopyShadow,
		Count
	};

	TileMergeGpu(unsigned InSeed, int InSubdivision, int InFieldColumns, int InFieldRows);

	bool Build(const model::TileMergeSettings& InSettings, cocos2d::Node* InColorParent);
	Layer& GetLayer(const ELayer InLayer) { return Layers[static_cast<size_t>(InLayer)]; }
	/** Shows a layer in this parent, building its shader on first use; false where the shader does not build. */
	bool ShowLayer(ELayer InLayer, const std::string& InFragment, cocos2d::Node* InParent);
	void HideLayer(ELayer InLayer);
	void SetCommonUniforms(cocos2d::GLProgramState* InState, const model::TileMergeSettings& InSettings) const;
	void ApplyShadowSettings(const model::TileMergeSettings& InSettings);

	unsigned Seed;
	int Subdivision;
	int Columns;
	int Rows;
	cocos2d::Texture2D* FieldA = nullptr;
	cocos2d::Texture2D* FieldB = nullptr;
	cocos2d::Texture2D* White = nullptr;
	cocos2d::Texture2D* Materials = nullptr;
	cocos2d::Texture2D* Canopy = nullptr;
	/** Clay detail inside the bricks (test: textures/merge/brick_surface.png when it exists). */
	cocos2d::Texture2D* BrickSurface = nullptr;
	float BrickSurfaceMix = 1.0f;
	/** Plaster patch shapes on bricks (test: textures/merge/plaster_mask.png when it exists). */
	cocos2d::Texture2D* PlasterMask = nullptr;
	cocos2d::Texture2D* Walls = nullptr;
	cocos2d::Vec2 CanopyShadowOffset;
	float CanopyShadowOpacity = 0.0f;
	std::array<Layer, static_cast<size_t>(ELayer::Count)> Layers;
	model::TileMergeSettings Settings;
};
} // namespace game::view::cocos
