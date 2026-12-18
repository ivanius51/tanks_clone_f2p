#pragma once

#include "model/component/Component.h"
#include "templates/TStoredString.h"

namespace game::model
{
/** What a tank is worth when it dies: score, coins, its drop table and the tanks it splits into. Plain data. */
class RewardData final : public IComponent
{
public:
	/** A tank without a split target splits into none, whatever the count says. */
	void Configure(int InScore, int InCoins, FPersistentString InDropTable, FPersistentString InSplitInto, int InSplitCount, float InSplitSpacingTiles);

	int GetScore() const { return Score; }
	int GetCoins() const { return Coins; }
	FPersistentString GetDropTable() const { return DropTable; }
	FPersistentString GetSplitInto() const { return SplitInto; }
	int GetSplitCount() const { return SplitCount; }
	float GetSplitSpacingTiles() const { return SplitSpacingTiles; }

private:
	int Score{ 100 };
	int Coins{ 10 };
	FPersistentString DropTable;
	FPersistentString SplitInto;
	int SplitCount{ 0 };
	float SplitSpacingTiles{ 0.0f };
};
} // namespace game::model
