#include "model/combat/RewardData.h"

namespace game::model
{

void RewardData::Configure(const int InScore, const int InCoins, const FPersistentString InDropTable, const FPersistentString InSplitInto, const int InSplitCount, const float InSplitSpacingTiles)
{
	Score = InScore;
	Coins = InCoins;
	DropTable = InDropTable;
	SplitInto = InSplitInto;
	SplitCount = InSplitInto.IsEmpty() ? 0 : InSplitCount;
	SplitSpacingTiles = InSplitSpacingTiles;
}

} // namespace game::model
