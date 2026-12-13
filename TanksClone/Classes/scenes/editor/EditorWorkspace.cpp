#include "scenes/editor/EditorWorkspace.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <utility>

#include "core/BuildInfo.h"
#include "core/ConfigReader.h"
#include "core/ResourceIds.h"
#include "game/level/EnemyCatalog.h"
#include "scenes/editor/EditorCommon.h"
#include "services/DevFiles.h"
#include "services/ConfigRefs.h"
#include "services/LevelLegendManager.h"
#include "model/base/ConfigNode.h"
#include "model/base/ResourceId.h"
#include "ports/IStorage.h"

namespace game::view::cocos
{
static_assert(model::EditorDocument::EmptyTile == tiles::Empty);

void EditorWorkspace::Load()
{
	Library.Load(GameContext::Get().GetStorage());

	if (!LevelLoader::HasCustom() || !LevelLoader::LoadCustom(Level))
	{
		Level = LevelLoader::CreateEmpty();
		Level.Rows[Level.Rows.Size() - 1][Level.Rows.Front().size() / 2] = tiles::PlayerSpawn;
		Level.Rows[0][0] = tiles::EnemySpawn;
	}
	if (!LevelLoader::HasOwnPools(Level))
	{
		Level.EnemyIds.Clear();
		for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
		{
			Level.EnemyIds.PushBack(Enemy.Id);
		}
	}

	LoadDocumentFromLevel();
	Document.SetProperty(std::string(editor::ShowEnemiesKey), std::to_string(Level.TotalEnemies));
}

void EditorWorkspace::ResetMap()
{
	const int Total{ Level.TotalEnemies };
	Level = LevelLoader::CreateEmpty();
	Level.TotalEnemies = Total;
	Level.MaxAlive = std::min(Total, editor::Style().MaxAlive);
	Level.EnemyIds.Clear();
	for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
	{
		Level.EnemyIds.PushBack(Enemy.Id);
	}
	Level.Rows[Level.Rows.Size() - 1][Level.Rows.Front().size() / 2] = tiles::PlayerSpawn;
	Level.Rows[0][0] = tiles::EnemySpawn;

	LoadDocumentFromLevel();
	Document.SetProperty(std::string(editor::ShowEnemiesKey), std::to_string(Level.TotalEnemies));
	History.Clear();
	OnMapReplaced(false);
}

void EditorWorkspace::SyncLevelFromDocument()
{
	Level.Rows = Document.GetRows();
	Level.Ground = Document.GetFloor();
	Level.Layers = Document.GetLayers();
	Level.TotalEnemies = std::atoi(Document.GetProperty(std::string(editor::ShowEnemiesKey)).c_str());
	Level.MaxAlive = std::min(Level.TotalEnemies, editor::Style().MaxAlive);
}

void EditorWorkspace::LoadDocumentFromLevel()
{
	Document = model::EditorDocument(Level.Rows, CollectUniqueTiles());
	Document.SetFloor(Level.Ground);
	Document.SetLayers(Level.Layers);
}

bool EditorWorkspace::CheckLevel()
{
	SyncLevelFromDocument();
	const std::string Problem{ LevelLoader::Validate(Level) };
	if (!Problem.empty())
	{
		Report(editor::Text(Problem), false);
		return false;
	}
	return true;
}

void EditorWorkspace::Save(const std::string& InCampaign)
{
	if (!CheckLevel())
	{
		return;
	}
	const bool bOriginal{ bHasCurrent && Current.Source != model::LibrarySource::Custom };
	if (model::ChooseSaveTarget(CanWriteSource(), bOriginal) == model::SaveTarget::SourceFile)
	{
		SaveToSourceFile();
	}
	else
	{
		SaveCustomCopy(InCampaign);
	}
}

std::string EditorWorkspace::CollectUniqueTiles() const
{
	std::string UniqueTiles;
	for (const model::LegendEntry& Entry : GameContext::Get<LevelLegendManager>().Get().GetEntries())
	{
		if (Entry.bUnique || Entry.Role == model::TileRole::Player)
		{
			UniqueTiles.push_back(Entry.Tile);
		}
	}
	return UniqueTiles;
}

void EditorWorkspace::ApplyLevel(LevelData InLevel)
{
	Level = std::move(InLevel);
	if (!LevelLoader::HasOwnPools(Level))
	{
		Level.EnemyIds.Clear();
		for (const auto& Enemy : GameContext::Get<EnemyCatalog>().GetAll())
		{
			Level.EnemyIds.PushBack(Enemy.Id);
		}
	}
	LoadDocumentFromLevel();
	Document.SetProperty(std::string(editor::ShowEnemiesKey), std::to_string(Level.TotalEnemies));
	History.Clear();
	OnMapReplaced(true);
}

void EditorWorkspace::NewLevel()
{
	StashCurrentDraft();
	bHasCurrent = false;
	NewKey = "new:" + std::to_string(++NewCounter);
	LevelData Empty{ LevelLoader::CreateEmpty() };
	Empty.Rows[Empty.Rows.Size() - 1][Empty.Rows.Front().size() / 2] = tiles::PlayerSpawn;
	Empty.Rows[0][0] = tiles::EnemySpawn;
	ApplyLevel(std::move(Empty));
}

TArray<model::LibraryEntry> EditorWorkspace::GetLibraryEntries() const
{
	const auto ToOriginals = [](const std::string_view InGroup)
	{
		TArray<model::LibraryOriginal> Originals;
		for (const auto& Entry : config_refs::ListGroupEntries(InGroup))
		{
			Originals.PushBack(model::LibraryOriginal{ Entry.Id, Entry.Path });
		}
		return Originals;
	};
	return model::BuildLibraryEntries(ToOriginals(ids::config_groups::Levels), ToOriginals("cfg.test_level."), Library);
}

bool EditorWorkspace::LoadEntry(const model::LibraryEntry& InEntry, LevelData& OutLevel) const
{
	if (InEntry.Source != model::LibrarySource::Custom)
	{
		return LevelLoader::Load(InEntry.Path, OutLevel);
	}
	const std::optional<std::string> Text{ GameContext::Get().GetStorage().ReadText(model::CustomLibrary::LevelFileName(InEntry.Id)) };
	const std::string ConfigId{ "custom." + InEntry.Id };
	return Text && GameContext::Get<ConfigReader>().LoadConfigText(*Text, ConfigId) && LevelLoader::Load(ConfigId, OutLevel);
}

std::string EditorWorkspace::GetCurrentKey() const
{
	return bHasCurrent ? std::to_string(static_cast<int>(Current.Source)) + ":" + Current.Id : NewKey;
}

void EditorWorkspace::StashCurrentDraft()
{
	if (History.GetSize() == 0)
	{
		return;
	}
	SyncLevelFromDocument();
	Draft Saved{ Level, Document, std::move(History) };
	Drafts[GetCurrentKey()] = std::move(Saved);
	History = model::EditorHistory();
}

bool EditorWorkspace::RestoreDraft(const std::string& InKey)
{
	auto* const FoundIt = Drafts.Find(InKey);
	if (!FoundIt)
	{
		return false;
	}
	Level = std::move(FoundIt->Level);
	Document = std::move(FoundIt->Document);
	History = std::move(FoundIt->History);
	Drafts.Remove(FPersistentString(InKey));
	OnMapReplaced(true);
	return true;
}

TArray<std::string> EditorWorkspace::GetNewDraftKeys() const
{
	TArray<std::string> Keys;
	for (const auto& Saved : Drafts)
	{
		if (Saved.Key.View().rfind("new:", 0) == 0)
		{
			Keys.PushBack(std::string(Saved.Key.View()));
		}
	}
	return Keys;
}

std::size_t EditorWorkspace::GetNewDraftCount() const
{
	return static_cast<std::size_t>(std::count_if(Drafts.begin(), Drafts.end(), [](const auto& InSaved)
		{ return InSaved.Key.View().rfind("new:", 0) == 0; }));
}

void EditorWorkspace::OpenNewDraft(const std::string& InKey)
{
	if (!bHasCurrent && NewKey == InKey)
	{
		return;
	}
	StashCurrentDraft();
	bHasCurrent = false;
	NewKey = InKey;
	RestoreDraft(InKey);
}

bool EditorWorkspace::HasDraft(const model::LibraryEntry& InEntry) const
{
	return Drafts.Find(std::to_string(static_cast<int>(InEntry.Source)) + ":" + InEntry.Id) != nullptr;
}

void EditorWorkspace::OpenEntry(const model::LibraryEntry& InEntry)
{
	const std::string Key{ std::to_string(static_cast<int>(InEntry.Source)) + ":" + InEntry.Id };
	if (bHasCurrent && Current.Source == InEntry.Source && Current.Id == InEntry.Id)
	{
		return;
	}
	StashCurrentDraft();
	if (Drafts.Find(Key) != nullptr)
	{
		Current = InEntry;
		bHasCurrent = true;
		RestoreDraft(Key);
		return;
	}
	LevelData Opened;
	if (!LoadEntry(InEntry, Opened))
	{
		Report(editor::Text("EDITOR_LIB_OPEN_FAILED"), false);
		return;
	}
	Current = InEntry;
	bHasCurrent = true;
	ApplyLevel(std::move(Opened));
}

bool EditorWorkspace::CanWriteSource() const
{
	return bHasDebugTools && !editor::Style().DevResourcesRoot.empty() && std::filesystem::is_directory(editor::Style().DevResourcesRoot);
}

void EditorWorkspace::SaveToSourceFile()
{
	const bool bSaved{ dev_files::Write(editor::Style().DevResourcesRoot, Current.Path, LevelLoader::ToJson(Level)) };
	Report(bSaved ? editor::Text("EDITOR_LIB_SAVED_SOURCE") : editor::Text("EDITOR_SAVE_FAILED"), bSaved);
}

void EditorWorkspace::SaveCustomCopy(const std::string& InCampaign)
{
	const bool bKeepId{ bHasCurrent && Current.Source == model::LibrarySource::Custom };
	const std::string Id{ bKeepId ? Current.Id : Library.MakeLevelId() };
	ports::IStorage& Storage{ GameContext::Get().GetStorage() };
	if (!Storage.WriteText(model::CustomLibrary::LevelFileName(Id), LevelLoader::ToJson(Level)))
	{
		Report(editor::Text("EDITOR_SAVE_FAILED"), false);
		return;
	}
	if (!Library.HasLevel(Id))
	{
		Library.AddLevel(Id, InCampaign);
		Library.Save(Storage);
	}
	LevelLoader::SaveCustom(Level);
	Current = model::LibraryEntry{ model::LibrarySource::Custom, Id, Id, std::string() };
	bHasCurrent = true;
	Report(editor::Text("EDITOR_SAVED"), true);
}

std::size_t EditorWorkspace::CountLibraryLevelsThatFailToOpen(const model::LibrarySource InSource) const
{
	std::size_t Failed{ 0 };
	for (const model::LibraryEntry& Entry : model::FilterLibraryEntries(GetLibraryEntries(), InSource))
	{
		LevelData Opened;
		if (!LoadEntry(Entry, Opened))
		{
			++Failed;
		}
	}
	return Failed;
}

void EditorWorkspace::SetHandlers(MapReplacedHandler InOnMapReplaced, MessageHandler InOnMessage)
{
	OnMapReplaced = std::move(InOnMapReplaced);
	OnMessage = std::move(InOnMessage);
}

void EditorWorkspace::Report(const std::string& InText, const bool bInGood)
{
	OnMessage(InText, bInGood);
}
} // namespace game::view::cocos
