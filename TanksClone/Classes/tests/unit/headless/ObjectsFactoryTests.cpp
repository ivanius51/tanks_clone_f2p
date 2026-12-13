#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/ObjectsFactoryTests.h"

#include <functional>

#include "core/GameContext.h"
#include "core/ObjectEnums.h"
#include "game/ObjectsFactory.h"
#include "tests/framework/TestFramework.h"
#include "viewmodel/GameObjectState.h"

namespace game::tests
{
namespace
{
	/** An object with no visual that counts its updates and can run an action inside one. */
	class UpdateProbe final : public viewmodel::GameObjectState
	{
	public:
		UpdateProbe() { StartUpdating(); }

		bool Build() override { return true; }

		void Update(const float InDelta) override
		{
			viewmodel::GameObjectState::Update(InDelta);
			++Updates;
			if (OnUpdate)
			{
				OnUpdate();
			}
		}

		void MarkType(const EObjectType InType) { SetType(InType); }

		int Updates{ 0 };
		std::function<void()> OnUpdate;
	};

	UpdateProbe* AddProbe(const EObjectType InType)
	{
		UpdateProbe* const Probe = new UpdateProbe();
		// The type decides which list a destroyed object leaves; without it the probes stay and later levels find them.
		Probe->MarkType(InType);
		GameContext::Get<ObjectsFactory>().Register(InType, FGameObjectHandle(Probe));
		return Probe;
	}
} // namespace

void AddObjectsFactoryTests(TestSuite& InSuite)
{
	InSuite.Add("ObjectsFactory: an update may remove and spawn objects while UpdateAll walks the lists", [](TestContext& InContext)
		{
			ObjectsFactory& Factory{ GameContext::Get<ObjectsFactory>() };
			UpdateProbe* const First = AddProbe(EObjectType::Pickup);
			UpdateProbe* const Second = AddProbe(EObjectType::Pickup);
			UpdateProbe* const Third = AddProbe(EObjectType::Pickup);
			UpdateProbe* const Fourth = AddProbe(EObjectType::Pickup);
			TArray<UpdateProbe*> Spawned;
			// Third has no visual, so destroying it frees it at once: its updates are counted out here, never read from it.
			int ThirdUpdates{ 0 };
			Third->OnUpdate = [&ThirdUpdates]()
			{ ++ThirdUpdates; };
			Second->OnUpdate = [&]()
			{
				Third->Destroy();
				for (int Index = 0; Index < 64; ++Index)
				{
					Spawned.PushBack(AddProbe(EObjectType::Pickup));
				}
				AddProbe(EObjectType::Ground)->Destroy();
			};

			Factory.UpdateAll(0.1f);
			InContext.ExpectEqual(First->Updates, 1, "the object before the one that acts is updated once");
			InContext.ExpectEqual(Second->Updates, 1, "the acting object is updated once");
			InContext.ExpectEqual(ThirdUpdates, 0, "an object destroyed earlier in the frame is not updated");
			InContext.ExpectEqual(Fourth->Updates, 1, "the object after a removed one is not skipped");
			InContext.ExpectEqual(static_cast<int>(Spawned.Size()), 64, "the update spawned its objects");
			for (const UpdateProbe* const Probe : Spawned)
			{
				InContext.ExpectEqual(Probe->Updates, 0, "an object spawned during the frame waits for the next one");
			}

			Second->OnUpdate = nullptr;
			Factory.UpdateAll(0.1f);
			InContext.ExpectEqual(ThirdUpdates, 0, "a destroyed object stays out of later frames");
			InContext.ExpectEqual(Spawned[0]->Updates, 1, "a spawned object is updated from the next frame");
			InContext.ExpectEqual(Spawned[63]->Updates, 1, "the last spawned object is updated from the next frame");

			First->Destroy();
			Second->Destroy();
			Fourth->Destroy();
			for (UpdateProbe* const Probe : Spawned)
			{
				Probe->Destroy();
			} });
}
} // namespace game::tests
