#include "tests/unit/headless/HeadlessOnly.h"
#include "tests/unit/headless/AttachmentTests.h"

#include "model/render/Attachment.h"
#include "tests/framework/TestFramework.h"

namespace game::tests
{
void AddAttachmentTests(TestSuite& InSuite)
{
	InSuite.Add("AttachmentSet: state changes are reported once, a pulse changes nothing", [](TestContext& InContext)
		{
			model::AttachmentSet Set;
			int Changes = 0;
			Set.SetListener([&](const model::Attachment&, model::AttachmentSet::EChange)
				{ ++Changes; });
			Set.Add({ "shield", "shield", "center", "", "", false });
			Set.Add({ "turret", "turret", "pivot", "tank_a", "cannon", true });
			InContext.ExpectEqual(Changes, 2, "adding is reported");

			Set.SetActive("shield", true);
			Set.SetActive("shield", true);
			InContext.ExpectEqual(Changes, 3, "the same state is not reported twice");
			InContext.Expect(Set.Find("shield")->bActive, "the shield is on");

			Set.SetVariant("turret", "cannon");
			InContext.ExpectEqual(Changes, 3, "the same variant is not reported");
			Set.SetVariant("turret", "rocket");
			InContext.ExpectEqual(Changes, 4, "a new variant is reported");

			Set.Pulse("shield");
			InContext.ExpectEqual(Changes, 5, "a pulse is reported");
			InContext.Expect(Set.Find("shield")->bActive, "a pulse keeps the state");
			Set.SetActive("missing", true);
			InContext.ExpectEqual(Changes, 5, "an unknown id is ignored");
		});
}
} // namespace game::tests
