#pragma once

#include <string>

#include "game/level/LevelLoader.h"
#include "model/editor/CustomLibrary.h"
#include "model/editor/EditorDocument.h"
#include "model/editor/EditorHistory.h"
#include "model/editor/EditorLibrary.h"
#include "templates/TContainers.h"
#include "templates/TFunction.h"

namespace game::view::cocos
{
/**
 * The levels the editor works on: the open one (data, document, undo history), unsaved drafts of the others, the user's
 * library, and opening and saving. It draws nothing; it tells the editor when the map was replaced.
 */
class EditorWorkspace
{
public:
	/** The argument is true when another level took the map's place, so a selection on the old one is gone. */
	using MapReplacedHandler = TFunction<void(bool)>;
	using MessageHandler = TFunction<void(const std::string&, bool)>;

	void SetHandlers(MapReplacedHandler InOnMapReplaced, MessageHandler InOnMessage);
	/** Reads the library and opens the last tested level, or an empty one. */
	void Load();

	LevelData& GetLevel() { return Level; }
	const LevelData& GetLevel() const { return Level; }
	model::EditorDocument& GetDocument() { return Document; }
	const model::EditorDocument& GetDocument() const { return Document; }
	model::EditorHistory& GetHistory() { return History; }
	const model::EditorHistory& GetHistory() const { return History; }
	model::CustomLibrary& GetLibrary() { return Library; }
	const model::CustomLibrary& GetLibrary() const { return Library; }
	bool HasCurrent() const { return bHasCurrent; }
	const model::LibraryEntry& GetCurrent() const { return Current; }
	const std::string& GetNewKey() const { return NewKey; }

	void ResetMap();
	void NewLevel();
	void OpenEntry(const model::LibraryEntry& InEntry);
	void OpenNewDraft(const std::string& InKey);
	bool HasDraft(const model::LibraryEntry& InEntry) const;
	/** Keys of the unsaved new levels that are not open now. */
	TArray<std::string> GetNewDraftKeys() const;
	std::size_t GetNewDraftCount() const;

	TArray<model::LibraryEntry> GetLibraryEntries() const;
	std::size_t CountLibraryLevelsThatFailToOpen(model::LibrarySource InSource) const;

	/** Brings the level data up to date and reports why it cannot be played, if it cannot. */
	bool CheckLevel();
	/** Writes the original file in a developer build, else a copy in the library; InCampaign takes a new copy. */
	void Save(const std::string& InCampaign);

private:
	/** Unsaved edits of a level the user left; coming back restores the map and its undo history. */
	struct Draft
	{
		LevelData Level;
		model::EditorDocument Document;
		model::EditorHistory History;
	};
	TMap<FPersistentString, Draft> Drafts;
	void ApplyLevel(LevelData InLevel);
	void LoadDocumentFromLevel();
	void SyncLevelFromDocument();
	std::string CollectUniqueTiles() const;
	bool LoadEntry(const model::LibraryEntry& InEntry, LevelData& OutLevel) const;
	std::string GetCurrentKey() const;
	void StashCurrentDraft();
	bool RestoreDraft(const std::string& InKey);
	bool CanWriteSource() const;
	void SaveToSourceFile();
	void SaveCustomCopy(const std::string& InCampaign);
	void Report(const std::string& InText, bool bInGood);

	MapReplacedHandler OnMapReplaced;
	MessageHandler OnMessage;

	LevelData Level;
	model::EditorDocument Document;
	model::EditorHistory History;
	model::CustomLibrary Library;
	std::string NewKey{ "new:1" };
	int NewCounter{ 1 };
	bool bHasCurrent{ false };
	model::LibraryEntry Current;
};
} // namespace game::view::cocos
