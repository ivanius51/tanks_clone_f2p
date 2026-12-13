#include "model/progression/UpgradeTree.h"
#include "templates/TContainers.h"

#include <cmath>
#include "model/base/ConfigNode.h"

namespace game::model
{

bool UpgradeTree::ReadBranch(const IConfigNode& InNode, UpgradeBranch& OutBranch)
{
	std::string IdText;
	if (!InNode.TryRead("id", IdText))
	{
		return false;
	}
	OutBranch.Id = FPersistentString{ IdText };
	OutBranch.bFromParent = InNode.GetValueOr("from_parent", false);
	return InNode.TryRead("origin", OutBranch.Origin) && InNode.TryRead("anchor", OutBranch.Anchor)
		   && InNode.TryRead("step", OutBranch.Step);
}

bool UpgradeTree::PatchBranchPoint(std::string& InOutText, const std::string_view InBranch, const std::string_view InKey, const Vec2f& InValue)
{
	const std::size_t List{ InOutText.find("\"branches\"") };
	const std::size_t Id{ List == std::string::npos ? List : InOutText.find("\"" + std::string(InBranch) + "\"", List) };
	if (Id == std::string::npos)
	{
		return false;
	}
	// a branch is a flat object: its braces enclose all its keys
	const std::size_t Begin{ InOutText.rfind('{', Id) };
	const std::size_t End{ InOutText.find('}', Id) };
	const std::size_t Key{ InOutText.find("\"" + std::string(InKey) + "\"", Begin) };
	if (Key == std::string::npos || Key > End)
	{
		return false;
	}
	std::size_t From{ InOutText.find('[', Key) };
	for (const float Number : { InValue.X, InValue.Y })
	{
		From = InOutText.find_first_of("-0123456789", From);
		if (From == std::string::npos)
		{
			return false;
		}
		const std::size_t To{ InOutText.find_first_not_of("-.0123456789", From) };
		const std::string Written{ std::to_string(std::lround(Number)) };
		InOutText.replace(From, To - From, Written);
		From += Written.size();
	}
	return true;
}

bool UpgradeTree::PatchNodeIcon(std::string& InOutText, const std::string_view InNode, const std::string_view InIcon)
{
	const std::size_t List{ InOutText.find("\"nodes\"") };
	const std::size_t Node{ List == std::string::npos ? List : InOutText.find("\"" + std::string(InNode) + "\"", List) };
	if (Node == std::string::npos)
	{
		return false;
	}
	const std::size_t End{ InOutText.find('}', Node) };
	const std::size_t Key{ InOutText.find("\"icon\"", Node) };
	if (Key == std::string::npos || Key > End)
	{
		return false;
	}
	const std::size_t From{ InOutText.find('"', InOutText.find(':', Key)) + 1 };
	InOutText.replace(From, InOutText.find('"', From) - From, InIcon);
	return true;
}

void UpgradeTree::SetBranches(const TArray<UpgradeBranch>& InBranches)
{
	Branches = InBranches;
}

TArray<FPersistentString> UpgradeTree::Build(const TArray<UpgradeTreeNode>& InNodes)
{
	Ids.Clear();
	Positions.Clear();
	Origins.Clear();
	Parents.Clear();
	TArray<FPersistentString> Skipped;
	TArray<FPersistentString> ParentIds;
	TArray<uint8_t> SideNodes;
	for (const UpgradeTreeNode& Node : InNodes)
	{
		const UpgradeBranch* const Branch = FindBranch(Node.Branch.View());
		if (!Branch)
		{
			Skipped.PushBack(Node.Id);
			continue;
		}
		Ids.PushBack(Node.Id);
		Positions.PushBack(Branch->Anchor + Branch->Step * static_cast<float>(Node.Step));
		Origins.PushBack(Branch->Origin);
		ParentIds.PushBack(Node.Parent);
		SideNodes.PushBack(Branch->bFromParent ? 1 : 0);
	}
	for (std::size_t Index = 0; Index < Ids.Size(); ++Index)
	{
		const int Parent{ ParentIds[Index].IsEmpty() ? -1 : FindNode(ParentIds[Index].View()) };
		const bool bSameBranch{ Parent >= 0 && Origins[Parent] == Origins[Index] };
		Parents.PushBack(bSameBranch || (Parent >= 0 && SideNodes[Index] != 0) ? Parent : -1);
	}
	return Skipped;
}

int UpgradeTree::GetNodeCount() const
{
	return static_cast<int>(Ids.Size());
}

int UpgradeTree::FindNode(const std::string_view InId) const
{
	for (std::size_t Index = 0; Index < Ids.Size(); ++Index)
	{
		if (Ids[Index] == InId)
		{
			return static_cast<int>(Index);
		}
	}
	return -1;
}

FPersistentString UpgradeTree::GetId(const int InIndex) const
{
	return Ids[InIndex];
}

Vec2f UpgradeTree::GetPosition(const int InIndex) const
{
	return Positions[InIndex];
}

Vec2f UpgradeTree::GetLinkStart(const int InIndex) const
{
	return Parents[InIndex] >= 0 ? Positions[Parents[InIndex]] : Origins[InIndex];
}

int UpgradeTree::GetParent(const int InIndex) const
{
	return Parents[InIndex];
}

const TArray<Vec2f>& UpgradeTree::GetPositions() const
{
	return Positions;
}

const UpgradeBranch* UpgradeTree::FindBranch(const std::string_view InId) const
{
	for (const UpgradeBranch& Branch : Branches)
	{
		if (Branch.Id == InId)
		{
			return &Branch;
		}
	}
	return nullptr;
}

} // namespace game::model
