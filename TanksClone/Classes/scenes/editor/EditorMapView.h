#pragma once

#include <string>

#include "cocos2d.h"

#include "model/render/MapViewport.h"
#include "services/ResourceHolder.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::model
{
class EditorDocument;
class EditorPalette;
class EditorToolController;
struct EditorCell;
struct EditorLayoutResult;
struct EditorPaletteEntry;
}

namespace game::view::cocos
{
/**
 * The scrolled and zoomed map of the level editor: tiles, floor tint, point markers, selection, scrollbars and minimap.
 * It only draws what the document, the tools and the dock layout say; nodes exist for the visible cells alone.
 */
class EditorMapView
{
public:
	EditorMapView(const model::EditorDocument& InDocument, const model::EditorPalette& InPalette, const model::EditorToolController& InTools,
		const model::EditorLayoutResult& InLayout);

	void Attach(cocos2d::Node* InParent);
	/** The point drawn with a ring: the one chosen in the palette, empty for none. */
	void SetSelectedPoint(TFunction<std::string()> InSelectedPoint) { SelectedPoint = std::move(InSelectedPoint); }

	/** Redraws everything, after the layout, the zoom or the map size changed. */
	void Rebuild();
	/** Redraws the cells that differ from what is shown. */
	void SyncCells();
	void RedrawAllCells();
	void RedrawChrome();
	void UpdateSelectionMark();
	bool IsMapSizeShown() const;

	void Scroll(const model::Vec2f& InDelta);
	void ApplyScroll();
	void SetZoom(float InZoom);
	void FitMap();

	bool FindCellAt(const model::Vec2f& InPoint, model::EditorCell& OutCell) const;
	float GetTileSize() const;
	float GetZoom() const { return Zoom; }
	bool IsAutoZoom() const { return bAutoZoom; }
	model::MapViewport& GetViewport() { return Viewport; }
	const model::MapViewport& GetViewport() const { return Viewport; }
	cocos2d::Node* GetClipNode() const { return MapClip; }

	void SyncTileset(const std::string& InTileset);
	const std::string& GetTileset() const { return Tileset; }
	std::string GetEntryFrame(const model::EditorPaletteEntry& InEntry) const;

private:
	cocos2d::Node* CreateTileNode(char InTile) const;
	void UpdateVisibleCells();
	void RefreshCell(const model::EditorCell& InCell);
	void RedrawMinimapTiles();
	void DrawFloorTint();
	void DrawPointMarkers();
	float ComputeFitZoom() const;

	const model::EditorDocument& Document;
	const model::EditorPalette& Palette;
	const model::EditorToolController& Tools;
	const model::EditorLayoutResult& Layout;
	TFunction<std::string()> SelectedPoint;

	ResourceHolder Atlases;
	std::string Tileset;
	model::MapViewport Viewport;
	float Zoom{ 1.0f };
	bool bAutoZoom{ true };
	TArray<std::string> ShownRows;
	TMap<long long, cocos2d::Node*> CellNodes;

	cocos2d::ClippingRectangleNode* MapClip{ nullptr };
	cocos2d::Node* MapContent{ nullptr };
	cocos2d::DrawNode* MapGround{ nullptr };
	cocos2d::DrawNode* MapChrome{ nullptr };
	cocos2d::DrawNode* MinimapTiles{ nullptr };
	cocos2d::DrawNode* SelectionMark{ nullptr };
};
} // namespace game::view::cocos
