#include "game/headless/NullView.h"

#include <algorithm>
#include <vector>

#include "core/ConfigReader.h"
#include "core/DataConverter.h"
#include "core/GameContext.h"
#include "core/ResourceIds.h"
#include "model/base/Log.h"
#include "services/ConfigRefs.h"
#include "viewmodel/GameObjectState.h"

namespace game::headless
{
namespace
{
	std::vector<NullObjectVisual*>& PendingDetaches()
	{
		static std::vector<NullObjectVisual*> Pending;
		return Pending;
	}
} // namespace

NullObjectVisual::~NullObjectVisual()
{
	if (bQueued)
	{
		std::vector<NullObjectVisual*>& Pending{ PendingDetaches() };
		Pending.erase(std::remove(Pending.begin(), Pending.end(), this), Pending.end());
	}
}

void NullObjectVisual::RemoveFromParentLater()
{
	if (!bQueued && !bDetached)
	{
		bQueued = true;
		PendingDetaches().push_back(this);
	}
}

void NullObjectVisual::Detach()
{
	bQueued = false;
	bDetached = true;
	const TFunction<void()> Detached{ OnDetached };
	if (Detached)
	{
		Detached();
	}
}

void NullObjectVisual::FlushPendingDetaches()
{
	while (!PendingDetaches().empty())
	{
		RunPendingDetaches();
	}
}

void NullObjectVisual::RunPendingDetaches()
{
	// A detach can destroy more objects, which wait for the next frame, as in the engine.
	std::vector<NullObjectVisual*> Now;
	Now.swap(PendingDetaches());
	for (NullObjectVisual* const Visual : Now)
	{
		Visual->bQueued = false;
	}
	for (NullObjectVisual* const Visual : Now)
	{
		Visual->Detach();
	}
}
NullObjectVisual::NullObjectVisual(const model::Vec2f& InSize)
	: Size(InSize)
{
}

NullViewFactory::NullViewFactory(const float InTileSize)
	: TileSize(InTileSize)
{
	const model::IConfigNode& Config{ GameContext::Get<ConfigReader>().GetConfig(config_refs::ResolveId(ids::configs::FrameSizes)) };
	const model::IConfigNode* const Frames = Config.FindChild("frames");
	if (!Frames)
	{
		model::Log::Warn("NullViewFactory: no frame sizes; every body is one tile");
		return;
	}
	for (const std::string& Name : Frames->GetKeys())
	{
		const model::IConfigNode* const Size = Frames->FindChild(Name);
		if (Size && Size->GetItemCount() == 2)
		{
			const std::optional<double> Width{ Size->GetItem(0)->ReadNumber() };
			const std::optional<double> Height{ Size->GetItem(1)->ReadNumber() };
			if (Width && Height)
			{
				FrameSizes.InsertOrAssign(FPersistentString{ Name }, model::Vec2f(static_cast<float>(*Width), static_cast<float>(*Height)));
			}
		}
	}
}

model::Vec2f NullViewFactory::FindSpriteSize(const model::JsonValue::Object& InData) const
{
	const model::JsonValue* const Texture = InData.Find("texture_path");
	if (!Texture || !Texture->IsString())
	{
		return model::Vec2f(TileSize, TileSize);
	}
	// The body of a tank is its hull frame, as in a real run; the full frame (with the turret) comes second.
	const std::string Name{ Texture->AsString() };
	for (const std::string& Candidate : { Name + "_hull", Name })
	{
		if (const model::Vec2f* const Found = FrameSizes.Find(std::string_view(Candidate)))
		{
			return *Found;
		}
	}
	return model::Vec2f(TileSize, TileSize);
}

bool NullViewFactory::Attach(GameObjectState& InObject, const EObjectType, const model::JsonValue::Object& InData, const ports::FViewLayer InLayer)
{
	if (!InLayer.Native || !InData.Find("node_type"))
	{
		return false;
	}
	auto Visual{ MakeUnique<NullObjectVisual>(FindSpriteSize(InData)) };
	// The config's own scale, which the engine applies to the node before the object reads it back.
	if (const model::JsonValue* const Scale = InData.Find("scale"))
	{
		if (Scale->IsNumber())
		{
			Visual->SetScale(Scale->AsFloat());
		}
		else if (Scale->IsArray() && Scale->GetArray().Size() >= 2)
		{
			Visual->SetScaleXY(DataConverter::ValueToVec2(*Scale));
		}
	}
	InObject.AdoptVisual(std::move(Visual));
	InObject.FitVisualToConfiguredSize(TileSize);
	return true;
}
} // namespace game::headless
