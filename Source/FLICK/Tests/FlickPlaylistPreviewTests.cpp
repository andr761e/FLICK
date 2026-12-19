#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "UI/FlickPlaylistPreview.h"
#include "UI/FlickMenuArtwork.h"
#include "Widgets/Input/SButton.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFlickCardPreviewTest, "FLICK.UI.PlaylistPreview",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFlickCardPreviewTest::RunTest(const FString& Parameters)
{
	using Art = EFlickMenuArtwork;
	for (const Art Card : {Art::Casual, Art::Competitive, Art::Training, Art::PrivateMatch, Art::Doubles,
		Art::Triples, Art::Bob, Art::Tutorial, Art::FreePlay, Art::BotMatch, Art::BobVsBot,
		Art::TrainingPracticeWide, Art::PracticePrecision, Art::PracticeSwitch, Art::PracticeKnockouts, Art::PracticeBob})
	{
		const FString Name = FlickMenuArtwork::AssetName(Card);
		TestTrue(Name, FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Playlist") / (Name + TEXT(".film"))));
	}
	auto Player = MakeShared<FFlickPlaylistPreview>();
	auto First = SNew(SButton);
	auto Second = SNew(SButton);
	const FName A = FlickMenuArtwork::AssetName(Art::Casual);
	const FName B = TEXT("FormatDuel");
	Player->Bind(First, A);
	Player->Bind(Second, B);
	const FPointerEvent Event;
	auto WaitForPicture = [&](FName Clip)
	{
		const double Limit = FPlatformTime::Seconds() + 5.;
		while (Player->Opacity(Clip) == 0.f && FPlatformTime::Seconds() < Limit)
		{
			Player->Tick(.01f, true);
			FPlatformProcess::Sleep(.002f);
		}
		return Player->Opacity(Clip) > 0.f;
	};

	Player->Tick(1.f, true);
	TestFalse(TEXT("No automatic playback"), Player->Zoomed(A));
	First->OnMouseEnter(First->GetCachedGeometry(), Event);
	Player->Tick(.08f, true);
	TestTrue(TEXT("Zoom leads the transition"), Player->Zoomed(A) && Player->Opacity(A) == 0.f);
	First->OnMouseLeave(Event);
	Player->Tick(.2f, true);
	TestNull(TEXT("Crossing quickly does not allocate a texture"), Player->GetBrush().GetResourceObject());

	First->OnMouseEnter(First->GetCachedGeometry(), Event);
	if (!TestTrue(TEXT("First clip decoded"), WaitForPicture(A))) return false;
	Player->Tick(.3f, true);
	TestEqual(TEXT("Fully visible"), Player->Opacity(A), 1.f);
	First->OnMouseLeave(Event);
	Player->Tick(.05f, true);
	TestTrue(TEXT("Fade on exit"), Player->Opacity(A) > 0.f && Player->Opacity(A) < 1.f);
	Second->OnMouseEnter(Second->GetCachedGeometry(), Event);
	TestEqual(TEXT("No stale picture on switch"), Player->Opacity(A), 0.f);
	if (!TestTrue(TEXT("New clip decoded"), WaitForPicture(B))) return false;
	Player->Tick(2.84f, true);
	TestTrue(TEXT("End dissolves into original"), Player->Opacity(B) > 0.f && Player->Opacity(B) < 1.f);
	Player->Tick(.3f, true);
	for (int32 I = 0; I < 50; ++I) Player->Tick(.1f, true);
	TestFalse(TEXT("Holding does not loop"), Player->Zoomed(B) || Player->Opacity(B) > 0.f);
	Second->OnMouseLeave(Event);
	Second->OnMouseEnter(Second->GetCachedGeometry(), Event);
	TestTrue(TEXT("Re-entry starts a new preview"), WaitForPicture(B));
	Player->Tick(.01f, false);
	TestNull(TEXT("Leaving Play releases the texture"), Player->GetBrush().GetResourceObject());
	return true;
}
#endif
