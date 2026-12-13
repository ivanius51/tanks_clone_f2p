#include "scenes/editor/EditorMapView.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "core/GameConstants.h"
#include "game/ResourceManifest.h"
#include "scenes/editor/EditorCommon.h"
#include "services/LevelLegendManager.h"
#include "ui/WidgetFactory.h"
#include "ui/Widgets.h"
#include "game/level/LevelLoader.h"
#include "model/editor/EditorDocument.h"
#include "model/editor/EditorLayout.h"
#include "model/editor/EditorPalette.h"
#include "model/editor/EditorTools.h"

namespace game::view::cocos
{
using editor::Paint;
using editor::Style;

namespace
{
	constexpr int ZMap{ 1 };
	constexpr int ZMapChrome{ 3 };
	constexpr int CellMargin{ 1 };
	constexpr float PointRadiusInTiles{ 0.3f };
	constexpr int PointCircleSegments{ 24 };
	constexpr int MaxMinimapSamples{ 96 };

	long long CellKey(const model::EditorCell& InCell)
	{
		return static_cast<long long>(InCell.Row) * 1000003LL + InCell.Column;
	}

	model::EditorCell CellOfKey(const long long InKey)
	{
		return model::EditorCell{ static_cast<int>(InKey / 1000003LL), static_cast<int>(InKey % 1000003LL) };
	}

	model::Color TileColor(const char InTile)
	{
		const model::LegendEntry* const Entry = GameContext::Get<LevelLegendManager>().Get().Find(InTile);
		if (!Entry)
		{
			return model::Color(200, 200, 200);
		}
		switch (Entry->Role)
		{
		case model::TileRole::Wall:
			return model::Color(150, 150, 165);
		case model::TileRole::Player:
			return model::Color(110, 220, 110);
		case model::TileRole::Spawner:
			return model::Color(235, 90, 80);
		case model::TileRole::Pickup:
		case model::TileRole::Crate:
			return model::Color(255, 205, 70);
		default:
			return model::Color(200, 140, 90);
		}
	}
}

EditorMapView::EditorMapView(const model::EditorDocument& InDocument, const model::EditorPalette& InPalette, const model::EditorToolController& InTools,
	const model::EditorLayoutResult& InLayout)
	: Document(InDocument)
	, Palette(InPalette)
	, Tools(InTools)
	, Layout(InLayout)
{
	const ResourceManifest Manifest;
	Tileset = Manifest.GetTilesetName("");
	Atlases.AddAtlas(Manifest.GetTilesetAtlas(Tileset));
}

void EditorMapView::Attach(cocos2d::Node* const InParent)
{
	MapClip = cocos2d::ClippingRectangleNode::create();
	InParent->addChild(MapClip, ZMap);

	auto Ground{ cocos2d::DrawNode::create() };
	MapClip->addChild(Ground, -1);
	MapGround = Ground;

	MapContent = cocos2d::Node::create();
	MapClip->addChild(MapContent);

	MinimapTiles = cocos2d::DrawNode::create();
	InParent->addChild(MinimapTiles, ZMapChrome - 1);
	MapChrome = cocos2d::DrawNode::create();
	InParent->addChild(MapChrome, ZMapChrome);
}

void EditorMapView::Rebuild()
{
	if (bAutoZoom)
	{
		Zoom = ComputeFitZoom();
	}
	Viewport.SetViewSize(Layout.MapView.Size);
	Viewport.SetContentSize(model::Vec2f(Document.GetColumnCount() * GetTileSize(), Document.GetRowCount() * GetTileSize()));
	MapClip->setClippingRegion(ToCocos(Layout.MapView));

	MapGround->clear();
	MapGround->drawSolidRect(ToCocos(Layout.MapView.Origin), ToCocos(Layout.MapView.Origin + Layout.MapView.Size), Paint(model::Color(12, 14, 20)));

	MapContent->removeAllChildren();
	CellNodes.Clear();
	auto MapSurface{ cocos2d::DrawNode::create() };
	const float Width{ Viewport.GetContentSize().X };
	const float Height{ Viewport.GetContentSize().Y };
	MapSurface->drawSolidRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(Width, Height), Paint(model::Color(24, 28, 38)));
	for (int Column = 0; Column <= Document.GetColumnCount(); ++Column)
	{
		MapSurface->drawLine(cocos2d::Vec2(Column * GetTileSize(), 0), cocos2d::Vec2(Column * GetTileSize(), Height), Paint(model::Color(255, 255, 255, 14)));
	}
	for (int Row = 0; Row <= Document.GetRowCount(); ++Row)
	{
		MapSurface->drawLine(cocos2d::Vec2(0, Row * GetTileSize()), cocos2d::Vec2(Width, Row * GetTileSize()), Paint(model::Color(255, 255, 255, 14)));
	}
	MapSurface->drawRect(cocos2d::Vec2(0, 0), cocos2d::Vec2(Width, Height), Paint(Style().PanelBorder));
	MapContent->addChild(MapSurface, -1);
	SelectionMark = cocos2d::DrawNode::create();
	MapContent->addChild(SelectionMark, 2);
	UpdateSelectionMark();
	ShownRows = Document.GetRows();

	ApplyScroll();
	RedrawMinimapTiles();
}

void EditorMapView::ApplyScroll()
{
	const model::Vec2f Scroll{ Viewport.GetScroll() };
	MapContent->setPosition(Layout.MapView.GetMinX() - Scroll.X, Layout.MapView.GetMinY() - Scroll.Y);
	UpdateVisibleCells();
	RedrawChrome();
}

void EditorMapView::Scroll(const model::Vec2f& InDelta)
{
	Viewport.ScrollBy(InDelta);
	ApplyScroll();
}

void EditorMapView::UpdateVisibleCells()
{
	const model::Vec2f Scroll{ Viewport.GetScroll() };
	const model::Vec2f View{ Viewport.GetViewSize() };
	const int Rows{ Document.GetRowCount() };
	const int Columns{ Document.GetColumnCount() };
	const int FirstColumn{ std::max(0, static_cast<int>(std::floor(Scroll.X / GetTileSize())) - CellMargin) };
	const int LastColumn{ std::min(Columns - 1, static_cast<int>(std::floor((Scroll.X + View.X) / GetTileSize())) + CellMargin) };
	const int FirstRow{ std::max(0, Rows - 1 - static_cast<int>(std::floor((Scroll.Y + View.Y) / GetTileSize())) - CellMargin) };
	const int LastRow{ std::min(Rows - 1, Rows - 1 - static_cast<int>(std::floor(Scroll.Y / GetTileSize())) + CellMargin) };

	for (auto Found = CellNodes.begin(); Found != CellNodes.end();)
	{
		const model::EditorCell Cell{ CellOfKey(Found->Key) };
		if (Cell.Row < FirstRow || Cell.Row > LastRow || Cell.Column < FirstColumn || Cell.Column > LastColumn)
		{
			Found->Value->removeFromParent();
			Found = CellNodes.Erase(Found);
		}
		else
		{
			++Found;
		}
	}
	for (int Row = FirstRow; Row <= LastRow; ++Row)
	{
		for (int Column = FirstColumn; Column <= LastColumn; ++Column)
		{
			const model::EditorCell Cell{ Row, Column };
			if (CellNodes.Find(CellKey(Cell)) == nullptr)
			{
				RefreshCell(Cell);
			}
		}
	}
}

void EditorMapView::RefreshCell(const model::EditorCell& InCell)
{
	auto* const Found = CellNodes.Find(CellKey(InCell));
	if (Found)
	{
		(*Found)->removeFromParent();
		CellNodes.Remove(CellKey(InCell));
	}

	cocos2d::Node* const Tile = CreateTileNode(Document.GetTile(InCell));
	if (!Tile)
	{
		return;
	}
	const model::Vec2f Centre{ Viewport.CellCenter(InCell, GetTileSize()) };
	Tile->setPosition(Centre.X, Centre.Y);
	Tile->setScale(Tile->getScale() * Zoom);
	MapContent->addChild(Tile);
	CellNodes[CellKey(InCell)] = Tile;
}

bool EditorMapView::IsMapSizeShown() const
{
	return ShownRows.Size() == Document.GetRows().Size() && (ShownRows.IsEmpty() || ShownRows.Front().size() == Document.GetRows().Front().size());
}

void EditorMapView::SyncCells()
{
	const TArray<std::string>& Rows{ Document.GetRows() };
	for (int Row = 0; Row < Document.GetRowCount(); ++Row)
	{
		if (Rows[Row] == ShownRows[Row])
		{
			continue;
		}
		for (int Column = 0; Column < Document.GetColumnCount(); ++Column)
		{
			if (Rows[Row][Column] != ShownRows[Row][Column])
			{
				RefreshCell(model::EditorCell{ Row, Column });
			}
		}
	}
	ShownRows = Rows;
	UpdateVisibleCells();
	RedrawMinimapTiles();
}

void EditorMapView::RedrawAllCells()
{
	for (auto Found = CellNodes.begin(); Found != CellNodes.end(); ++Found)
	{
		Found->Value->removeFromParent();
	}
	CellNodes.Clear();
	ShownRows = Document.GetRows();
	UpdateVisibleCells();
	RedrawMinimapTiles();
}

void EditorMapView::RedrawChrome()
{
	MapChrome->clear();
	const auto Fill = [this](const model::RectF& InRect, const model::Color& InColor)
	{
		MapChrome->drawSolidRect(ToCocos(InRect.Origin), ToCocos(InRect.Origin + InRect.Size), Paint(InColor));
	};
	Fill(Layout.HorizontalBar, Style().PanelColor);
	Fill(Layout.VerticalBar, Style().PanelColor);
	if (Viewport.CanScrollX())
	{
		Fill(Viewport.GetHorizontalThumb(Layout.HorizontalBar), Style().PanelBorder);
	}
	if (Viewport.CanScrollY())
	{
		Fill(Viewport.GetVerticalThumb(Layout.VerticalBar), Style().PanelBorder);
	}

	const model::RectF& Minimap{ Layout.Minimap };
	if (Minimap.Size.X > 0.0f && (Viewport.CanScrollX() || Viewport.CanScrollY()))
	{
		const model::RectF Shown{ Viewport.GetMinimapViewRect(Minimap) };
		MapChrome->drawRect(ToCocos(Shown.Origin), ToCocos(Shown.Origin + Shown.Size), Paint(model::Color(255, 205, 70)));
		MapChrome->drawRect(ToCocos(Minimap.Origin), ToCocos(Minimap.Origin + Minimap.Size), Paint(Style().PanelBorder));
	}
	DrawFloorTint();
	DrawPointMarkers();
}

void EditorMapView::RedrawMinimapTiles()
{
	MinimapTiles->clear();
	const model::RectF& Minimap{ Layout.Minimap };
	if (Minimap.Size.X <= 0.0f || !(Viewport.CanScrollX() || Viewport.CanScrollY()) || Document.GetColumnCount() == 0)
	{
		return;
	}
	MinimapTiles->drawSolidRect(ToCocos(Minimap.Origin), ToCocos(Minimap.Origin + Minimap.Size), Paint(model::Color(10, 12, 18, 220)));

	const model::RectF Content{ Viewport.GetMinimapContentRect(Minimap) };
	const int Rows{ Document.GetRowCount() };
	const int Columns{ Document.GetColumnCount() };
	const int StepRow{ std::max(1, (Rows + MaxMinimapSamples - 1) / MaxMinimapSamples) };
	const int StepColumn{ std::max(1, (Columns + MaxMinimapSamples - 1) / MaxMinimapSamples) };
	const float CellWidth{ Content.Size.X / Columns };
	const float CellHeight{ Content.Size.Y / Rows };
	for (int Row = 0; Row < Rows; Row += StepRow)
	{
		for (int Column = 0; Column < Columns; Column += StepColumn)
		{
			const char Tile{ Document.GetTile({ Row, Column }) };
			if (Tile == tiles::Empty)
			{
				continue;
			}
			const float X{ Content.GetMinX() + Column * CellWidth };
			const float Y{ Content.GetMaxY() - (Row + StepRow) * CellHeight };
			MinimapTiles->drawSolidRect(cocos2d::Vec2(X, Y), cocos2d::Vec2(X + std::max(1.0f, CellWidth * StepColumn), Y + std::max(1.0f, CellHeight * StepRow)),
				Paint(TileColor(Tile)));
		}
	}
}

void EditorMapView::DrawFloorTint()
{
	const model::LevelLegend& Legend{ GameContext::Get<LevelLegendManager>().Get() };
	const float Tile{ GetTileSize() };
	const model::Vec2f Scroll{ Viewport.GetScroll() };
	for (std::size_t Row = 0; Row < Document.GetFloor().Size(); ++Row)
	{
		for (std::size_t Column = 0; Column < Document.GetFloor()[Row].size(); ++Column)
		{
			const model::GroundEntry* const Floor = Legend.FindGround(Document.GetFloor()[Row][Column]);
			if (!Floor)
			{
				continue;
			}
			const model::Vec2f Centre{ Viewport.CellCenter(model::EditorCell{ static_cast<int>(Row), static_cast<int>(Column) }, Tile) };
			const model::Vec2f Screen{ Layout.MapView.Origin + Centre - Scroll };
			if (!Layout.MapView.Contains(Screen))
			{
				continue;
			}
			const float Half{ Tile * 0.5f };
			MapChrome->drawSolidRect(cocos2d::Vec2(Screen.X - Half, Screen.Y - Half), cocos2d::Vec2(Screen.X + Half, Screen.Y + Half), Paint(model::Color(Floor->Tint.R, Floor->Tint.G, Floor->Tint.B, 110)));
		}
	}
}

void EditorMapView::DrawPointMarkers()
{
	const float Tile{ GetTileSize() };
	const std::string Selected{ SelectedPoint() };
	const model::Vec2f Scroll{ Viewport.GetScroll() };
	for (const model::LevelPoint& Point : Document.GetLayers().GetPoints())
	{
		const model::Vec2f Centre{ Viewport.CellCenter(model::EditorCell{ Point.Row, Point.Column }, Tile) };
		const model::Vec2f Screen{ Layout.MapView.Origin + Centre - Scroll };
		if (!Layout.MapView.Contains(Screen))
		{
			continue;
		}
		const float Radius{ Tile * PointRadiusInTiles };
		const cocos2d::Vec2 Position(Screen.X, Screen.Y);
		MapChrome->drawSolidCircle(Position, Radius, 0.0f, PointCircleSegments, Paint(model::Color(226, 75, 74)));
		if (Point.Name == Selected)
		{
			MapChrome->drawCircle(Position, Radius, 0.0f, PointCircleSegments, false, Paint(model::Color(255, 255, 255)));
		}
	}
}

void EditorMapView::UpdateSelectionMark()
{
	SelectionMark->clear();
	if (!Tools.HasSelection())
	{
		return;
	}
	const model::Vec2f Centre{ Viewport.CellCenter(Tools.GetSelection(), GetTileSize()) };
	const float Half{ GetTileSize() / 2 };
	const model::Color Color{ Tools.IsMovePending() ? model::Color(255, 140, 40) : model::Color(255, 205, 70) };
	SelectionMark->drawRect(cocos2d::Vec2(Centre.X - Half, Centre.Y - Half), cocos2d::Vec2(Centre.X + Half, Centre.Y + Half), Paint(Color));
	SelectionMark->drawRect(cocos2d::Vec2(Centre.X - Half + 1, Centre.Y - Half + 1), cocos2d::Vec2(Centre.X + Half - 1, Centre.Y + Half - 1), Paint(Color));
}

cocos2d::Node* EditorMapView::CreateTileNode(const char InTile) const
{
	const model::EditorPaletteEntry* const Entry = Palette.FindByTile(InTile);
	if (!Entry || Entry->Icon == model::PaletteIcon::Erase)
	{
		return nullptr;
	}

	auto Tile{ widgets::CreateFrameSprite(GetEntryFrame(*Entry)) };
	if (Tile)
	{
		Tile->setScale(Entry->MapScale);
	}
	return Tile;
}

std::string EditorMapView::GetEntryFrame(const model::EditorPaletteEntry& InEntry) const
{
	return InEntry.Icon == model::PaletteIcon::TilesetFrame ? ResourceManifest::GetTilesetFrame(Tileset, InEntry.Frame) : InEntry.Frame;
}

bool EditorMapView::FindCellAt(const model::Vec2f& InPoint, model::EditorCell& OutCell) const
{
	if (!Layout.MapView.Contains(InPoint))
	{
		return false;
	}
	return Viewport.CellAt(Viewport.ViewToContent(InPoint - Layout.MapView.Origin), GetTileSize(), OutCell);
}

float EditorMapView::GetTileSize() const
{
	return game::TileSize * Zoom;
}

void EditorMapView::SetZoom(const float InZoom)
{
	bAutoZoom = false;
	Zoom = std::clamp(InZoom, Style().MinZoom, Style().MaxZoom);
	Rebuild();
}

float EditorMapView::ComputeFitZoom() const
{
	if (Document.GetColumnCount() == 0 || Document.GetRowCount() == 0)
	{
		return Zoom;
	}
	const model::Vec2f View{ Layout.MapView.Size };
	const float Fit{ std::min(View.X / (Document.GetColumnCount() * game::TileSize), View.Y / (Document.GetRowCount() * game::TileSize)) };
	return std::clamp(Fit, Style().MinZoom, Style().MaxZoom);
}

void EditorMapView::FitMap()
{
	SetZoom(ComputeFitZoom());
	bAutoZoom = true;
}

void EditorMapView::SyncTileset(const std::string& InTileset)
{
	const ResourceManifest Manifest;
	const std::string Wanted{ Manifest.GetTilesetName(InTileset) };
	if (Wanted != Tileset)
	{
		Tileset = Wanted;
		Atlases.AddAtlas(Manifest.GetTilesetAtlas(Tileset));
	}
}

} // namespace game::view::cocos
