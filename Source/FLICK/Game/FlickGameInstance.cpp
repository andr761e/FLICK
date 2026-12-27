#include "Game/FlickGameInstance.h"
#include "Game/FlickReplaySubsystem.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "Game/FlickProgressionSubsystem.h"
#include "Online/FlickAchievementSubsystem.h"

#include "Core/FlickPieceArchetypeRules.h"
#include "Core/FlickVisualSettings.h"
#include "MoviePlayer.h"
#include "UI/FlickLoadingScreen.h"
#include "Core/FlickCosmeticCatalog.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SThrobber.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
	const TCHAR* FlickSettingsSection = TEXT("FLICK.GameplaySettings");
	const TCHAR* FlickProfileSection = TEXT("FLICK.ProfileStats");
	const TCHAR* FlickCasualProfileSection = TEXT("FLICK.ProfileStats.Casual");
	const TCHAR* FlickCompetitiveProfileSection = TEXT("FLICK.ProfileStats.Competitive");
	constexpr int32 MaxLoadoutSlots = 4;
	constexpr int32 MaxClassNameLength = 16;
	constexpr int32 MaxRecentProfileMatches = 8;
	const TCHAR* AccoladeConfigKeys[FlickAccoladeCount] =
	{
		TEXT("Accolade.SwitchKnockout"), TEXT("Accolade.DividerBank"), TEXT("Accolade.TrapShot"),
		TEXT("Accolade.DominoKnockout"), TEXT("Accolade.TeamWipeout"), TEXT("Accolade.PerfectTrade"),
		TEXT("Accolade.LongRangeKnockout"), TEXT("Accolade.Pinball"), TEXT("Accolade.PrecisionKnockout"),
		TEXT("Accolade.BuzzerBeater"), TEXT("Accolade.FlawlessRound")
	};

	int32 AddProfileCounter(const int32 CurrentValue, const int32 AddedValue)
	{
		return static_cast<int32>(FMath::Min<int64>(
			static_cast<int64>(MAX_int32),
			static_cast<int64>(FMath::Max(0, CurrentValue)) + FMath::Max(0, AddedValue)));
	}

	void LoadPlaylistStats(const TCHAR* Section, FFlickProfileStats& Stats)
	{
		GConfig->GetInt(Section, TEXT("MatchesPlayed"), Stats.MatchesPlayed, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Wins"), Stats.Wins, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Points"), Stats.Points, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Knockouts"), Stats.Knockouts, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("DoubleKnockouts"), Stats.DoubleKnockouts, GGameUserSettingsIni);
		GConfig->GetInt(Section, TEXT("Shots"), Stats.Shots, GGameUserSettingsIni);
		Stats.AccoladeCounts.Init(0, FlickAccoladeCount);
		for (int32 Index = 0; Index < FlickAccoladeCount; ++Index)
		{
			GConfig->GetInt(Section, AccoladeConfigKeys[Index], Stats.AccoladeCounts[Index], GGameUserSettingsIni);
			Stats.AccoladeCounts[Index] = FMath::Max(0, Stats.AccoladeCounts[Index]);
		}
		Stats.MatchesPlayed = FMath::Max(0, Stats.MatchesPlayed);
		Stats.Wins = FMath::Clamp(Stats.Wins, 0, Stats.MatchesPlayed);
		Stats.Points = FMath::Max(0, Stats.Points);
		Stats.Knockouts = FMath::Max(0, Stats.Knockouts);
		Stats.DoubleKnockouts = FMath::Max(0, Stats.DoubleKnockouts);
		Stats.Shots = FMath::Max(0, Stats.Shots);
	}

	void SavePlaylistStats(const TCHAR* Section, const FFlickProfileStats& Stats)
	{
		GConfig->SetInt(Section, TEXT("MatchesPlayed"), Stats.MatchesPlayed, GGameUserSettingsIni);
		GConfig->SetInt(Section, TEXT("Wins"), Stats.Wins, GGameUserSettingsIni);
		GConfig->SetInt(Section, TEXT("Points"), Stats.Points, GGameUserSettingsIni);
		GConfig->SetInt(Section, TEXT("Knockouts"), Stats.Knockouts, GGameUserSettingsIni);
		GConfig->SetInt(Section, TEXT("DoubleKnockouts"), Stats.DoubleKnockouts, GGameUserSettingsIni);
		GConfig->SetInt(Section, TEXT("Shots"), Stats.Shots, GGameUserSettingsIni);
		for (int32 Index = 0; Index < FlickAccoladeCount; ++Index)
		{
			GConfig->SetInt(Section, AccoladeConfigKeys[Index],
				Stats.GetAccoladeCount(static_cast<EFlickAccolade>(Index)), GGameUserSettingsIni);
		}
	}

	FFlickProfileStats CombinePlaylistStats(const FFlickProfileStats& Casual, const FFlickProfileStats& Competitive)
	{
		FFlickProfileStats Total;
		Total.MatchesPlayed = AddProfileCounter(Casual.MatchesPlayed, Competitive.MatchesPlayed);
		Total.Wins = AddProfileCounter(Casual.Wins, Competitive.Wins);
		Total.Points = AddProfileCounter(Casual.Points, Competitive.Points);
		Total.Knockouts = AddProfileCounter(Casual.Knockouts, Competitive.Knockouts);
		Total.DoubleKnockouts = AddProfileCounter(Casual.DoubleKnockouts, Competitive.DoubleKnockouts);
		Total.Shots = AddProfileCounter(Casual.Shots, Competitive.Shots);
		Total.AccoladeCounts.Init(0, FlickAccoladeCount);
		for (int32 Index = 0; Index < FlickAccoladeCount; ++Index)
		{
			const EFlickAccolade Accolade = static_cast<EFlickAccolade>(Index);
			Total.AccoladeCounts[Index] = AddProfileCounter(
				Casual.GetAccoladeCount(Accolade), Competitive.GetAccoladeCount(Accolade));
		}
		return Total;
	}

	TArray<EFlickPieceArchetype> MakeDefaultLoadout()
	{
		return FlickPieceArchetypeRules::GetPreset(EFlickLineupPreset::Balanced);
	}

	void EnsureUniqueLoadout(
		TArray<EFlickPieceArchetype>& Loadout,
		const TArray<EFlickPieceArchetype>& PreferredReplacements)
	{
		TArray<EFlickPieceArchetype> UsedArchetypes;
		for (int32 SlotIndex = 0; SlotIndex < Loadout.Num(); ++SlotIndex)
		{
			if (!UsedArchetypes.Contains(Loadout[SlotIndex]))
			{
				UsedArchetypes.Add(Loadout[SlotIndex]);
				continue;
			}

			bool bReplaced = false;
			for (const EFlickPieceArchetype Candidate : PreferredReplacements)
			{
				if (!UsedArchetypes.Contains(Candidate))
				{
					Loadout[SlotIndex] = Candidate;
					UsedArchetypes.Add(Candidate);
					bReplaced = true;
					break;
				}
			}
			for (int32 Value = 0; !bReplaced && Value < FlickPieceArchetypeRules::ArchetypeCount; ++Value)
			{
				const EFlickPieceArchetype Candidate = static_cast<EFlickPieceArchetype>(Value);
				if (!UsedArchetypes.Contains(Candidate))
				{
					Loadout[SlotIndex] = Candidate;
					UsedArchetypes.Add(Candidate);
					bReplaced = true;
				}
			}
		}
	}

	void SetUniqueLoadoutPiece(
		TArray<EFlickPieceArchetype>& Loadout,
		const int32 SlotIndex,
		const EFlickPieceArchetype Archetype)
	{
		const int32 ExistingSlot = Loadout.Find(Archetype);
		if (ExistingSlot != INDEX_NONE && ExistingSlot != SlotIndex)
		{
			Swap(Loadout[ExistingSlot], Loadout[SlotIndex]);
			return;
		}
		Loadout[SlotIndex] = Archetype;
	}

	void LoadLoadout(
		const TCHAR* Key,
		const TArray<EFlickPieceArchetype>& DefaultLoadout,
		TArray<EFlickPieceArchetype>& OutLoadout)
	{
		OutLoadout = DefaultLoadout;
		TArray<FString> SavedValues;
		GConfig->GetArray(FlickSettingsSection, Key, SavedValues, GGameUserSettingsIni);
		for (int32 Index = 0; Index < FMath::Min(SavedValues.Num(), MaxLoadoutSlots); ++Index)
		{
			const int32 Value = FMath::Clamp(
				FCString::Atoi(*SavedValues[Index]),
				static_cast<int32>(EFlickPieceArchetype::Standard),
				static_cast<int32>(EFlickPieceArchetype::Toppler));
			OutLoadout[Index] = static_cast<EFlickPieceArchetype>(Value);
		}
		EnsureUniqueLoadout(OutLoadout, DefaultLoadout);
	}

	TArray<FString> SaveLoadout(const TArray<EFlickPieceArchetype>& Loadout)
	{
		TArray<FString> SavedValues;
		SavedValues.Reserve(MaxLoadoutSlots);
		for (int32 Index = 0; Index < MaxLoadoutSlots; ++Index)
		{
			const EFlickPieceArchetype Archetype = Loadout.IsValidIndex(Index)
				? Loadout[Index]
				: EFlickPieceArchetype::Standard;
			SavedValues.Add(FString::FromInt(static_cast<int32>(Archetype)));
		}
		return SavedValues;
	}

	int32 GetClassIndex(const EFlickLineupPreset Preset)
	{
		switch (Preset)
		{
		case EFlickLineupPreset::Power: return 1;
		case EFlickLineupPreset::Speed: return 2;
		case EFlickLineupPreset::Control: return 3;
		case EFlickLineupPreset::Balanced:
		case EFlickLineupPreset::Custom:
		default: return 0;
		}
	}

	bool ParseProfileMatchRecord(const FString& Value, FFlickProfileMatchRecord& OutRecord)
	{
		TArray<FString> Fields;
		Value.ParseIntoArray(Fields, TEXT("|"), false);
		if (Fields.Num() != 10)
		{
			return false;
		}
		OutRecord.CompletedUnixTime = FMath::Max<int64>(0, FCString::Atoi64(*Fields[0]));
		OutRecord.Variant = NormalizeMatchVariant(static_cast<EFlickMatchVariant>(FMath::Clamp(FCString::Atoi(*Fields[1]), 0, 2)));
		OutRecord.PlayersPerTeam = FMath::Clamp(FCString::Atoi(*Fields[2]), 1, 3);
		OutRecord.bRanked = FCString::Atoi(*Fields[3]) != 0;
		OutRecord.bWon = FCString::Atoi(*Fields[4]) != 0;
		OutRecord.bDraw = FCString::Atoi(*Fields[5]) != 0;
		OutRecord.Points = FMath::Max(0, FCString::Atoi(*Fields[6]));
		OutRecord.Knockouts = FMath::Max(0, FCString::Atoi(*Fields[7]));
		OutRecord.DoubleKnockouts = FMath::Max(0, FCString::Atoi(*Fields[8]));
		OutRecord.Shots = FMath::Max(0, FCString::Atoi(*Fields[9]));
		return true;
	}

	FString SaveProfileMatchRecord(const FFlickProfileMatchRecord& Record)
	{
		return FString::Printf(
			TEXT("%lld|%d|%d|%d|%d|%d|%d|%d|%d|%d"),
			static_cast<long long>(Record.CompletedUnixTime),
			static_cast<int32>(Record.Variant),
			Record.PlayersPerTeam,
			Record.bRanked ? 1 : 0,
			Record.bWon ? 1 : 0,
			Record.bDraw ? 1 : 0,
			Record.Points,
			Record.Knockouts,
			Record.DoubleKnockouts,
			Record.Shots);
	}
}

void FFlickProfileStats::RecordMatch(
	const int32 MatchPoints,
	const int32 MatchKnockouts,
	const int32 MatchDoubleKnockouts,
	const int32 MatchShots,
	const bool bWon)
{
	MatchesPlayed = AddProfileCounter(MatchesPlayed, 1);
	Wins = AddProfileCounter(Wins, bWon ? 1 : 0);
	Points = AddProfileCounter(Points, MatchPoints);
	Knockouts = AddProfileCounter(Knockouts, MatchKnockouts);
	DoubleKnockouts = AddProfileCounter(DoubleKnockouts, MatchDoubleKnockouts);
	Shots = AddProfileCounter(Shots, MatchShots);
}

void FFlickProfileStats::RecordAccolades(const TArray<int32>& MatchAccoladeCounts)
{
	if (AccoladeCounts.Num() != FlickAccoladeCount)
	{
		AccoladeCounts.SetNumZeroed(FlickAccoladeCount);
	}
	for (int32 Index = 0; Index < FlickAccoladeCount; ++Index)
	{
		AccoladeCounts[Index] = AddProfileCounter(
			AccoladeCounts[Index],
			MatchAccoladeCounts.IsValidIndex(Index) ? MatchAccoladeCounts[Index] : 0);
	}
}

int32 FFlickProfileStats::GetTotalAccolades() const
{
	int32 Total = 0;
	for (const int32 Count : AccoladeCounts)
	{
		Total = AddProfileCounter(Total, Count);
	}
	return Total;
}

int32 FFlickProfileStats::GetAccoladeCount(const EFlickAccolade Accolade) const
{
	const int32 Index = static_cast<int32>(Accolade);
	return AccoladeCounts.IsValidIndex(Index) ? FMath::Max(0, AccoladeCounts[Index]) : 0;
}

const FFlickProfileStats& UFlickGameInstance::GetProfileStatsForView(const EFlickProfileStatsView View) const
{
	switch (View)
	{
	case EFlickProfileStatsView::Casual: return CasualProfileStats;
	case EFlickProfileStatsView::Competitive: return CompetitiveProfileStats;
	case EFlickProfileStatsView::Total:
	default: return ProfileStats;
	}
}

void UFlickGameInstance::Init()
{
	Super::Init();
	if (!IsRunningCommandlet() && !IsRunningDedicatedServer()) FlickVisualSettings::ApplySaved();

	bStartupPresentationComplete = FParse::Param(FCommandLine::Get(), TEXT("FlickSkipIntro"));
	if (!bStartupPresentationComplete && !IsRunningCommandlet() && !IsRunningDedicatedServer())
	{
		FSlateFontInfo LoadingStatusFont = FCoreStyle::GetDefaultFontStyle("Bold", 18);
		LoadingStatusFont.LetterSpacing = 180;
		FLoadingScreenAttributes LoadingScreen;
		LoadingScreen.MinimumLoadingScreenDisplayTime = 1.35f;
		LoadingScreen.bAutoCompleteWhenLoadingCompletes = false;
		LoadingScreen.bWaitForManualStop = true;
		LoadingScreen.bMoviesAreSkippable = false;
		LoadingScreen.WidgetLoadingScreen =
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.0f, 0.002f, 0.006f, 1.0f))
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					SNew(SThrobber)
					.NumPieces(3)
					.Animate(SThrobber::All)
					.RenderTransform(FSlateRenderTransform(FScale2D(1.5f)))
					.RenderTransformPivot(FVector2D(0.5f, 0.5f))
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(22.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(FText::FromString(TEXT("INITIALIZING ARENA")))
					.Font(LoadingStatusFont)
					.ColorAndOpacity(FLinearColor(0.0f, 0.82f, 1.0f, 1.0f))
				]
			];
		GetMoviePlayer()->SetupLoadingScreen(LoadingScreen);
		bStartupLoadingScreenConfigured = GetMoviePlayer()->PlayMovie();
	}

	int32 VariantValue = static_cast<int32>(SelectedMatchVariant);
	GConfig->GetInt(FlickSettingsSection, TEXT("SelectedMatchVariant"), VariantValue, GGameUserSettingsIni);
	VariantValue = FMath::Clamp(VariantValue, 0, 2);
	SelectedMatchVariant = NormalizeMatchVariant(static_cast<EFlickMatchVariant>(VariantValue));
	LoadLoadout(TEXT("Player1Loadout"), MakeDefaultLoadout(), Player1Loadout);
	LoadLoadout(TEXT("Player2Loadout"), MakeDefaultLoadout(), Player2Loadout);
	// Class 1 inherits the old Player 1 lineup on first launch so existing edits
	// are preserved when migrating from the previous single-loadout editor.
	LoadLoadout(TEXT("Class1Loadout"), Player1Loadout, Class1Loadout);
	LoadLoadout(TEXT("Class2Loadout"), FlickPieceArchetypeRules::GetPreset(EFlickLineupPreset::Power), Class2Loadout);
	LoadLoadout(TEXT("Class3Loadout"), FlickPieceArchetypeRules::GetPreset(EFlickLineupPreset::Speed), Class3Loadout);
	LoadLoadout(TEXT("Class4Loadout"), FlickPieceArchetypeRules::GetPreset(EFlickLineupPreset::Control), Class4Loadout);
	ClassNames = { TEXT("Balanced"), TEXT("Power"), TEXT("Speed"), TEXT("Control") };
	TArray<FString> SavedClassNames;
	GConfig->GetArray(FlickSettingsSection, TEXT("ClassNames"), SavedClassNames, GGameUserSettingsIni);
	for (int32 Index = 0; Index < FMath::Min(SavedClassNames.Num(), ClassNames.Num()); ++Index)
	{
		SavedClassNames[Index].TrimStartAndEndInline();
		if (!SavedClassNames[Index].IsEmpty())
		{
			ClassNames[Index] = SavedClassNames[Index].Left(MaxClassNameLength);
		}
	}

	GConfig->GetBool(FlickSettingsSection, TEXT("AimGuideEnabled"), bAimGuideEnabled, GGameUserSettingsIni);
	GConfig->GetBool(FlickSettingsSection, TEXT("ImpactEffectsEnabled"), bImpactEffectsEnabled, GGameUserSettingsIni);
	GConfig->GetBool(FlickSettingsSection, TEXT("ControlOverviewEnabled"), bControlOverviewEnabled, GGameUserSettingsIni);
	int32 BotDifficultyValue = static_cast<int32>(BotDifficulty);
	GConfig->GetInt(FlickSettingsSection, TEXT("BotDifficulty"), BotDifficultyValue, GGameUserSettingsIni);
	BotDifficulty = static_cast<EFlickBotDifficulty>(FMath::Clamp(
		BotDifficultyValue,
		static_cast<int32>(EFlickBotDifficulty::Easy),
		static_cast<int32>(EFlickBotDifficulty::Expert)));
	GConfig->GetFloat(FlickSettingsSection, TEXT("CameraShakeIntensity"), CameraShakeIntensity, GGameUserSettingsIni);
	GConfig->GetBool(FlickSettingsSection, TEXT("ReplayMusicMutedForStreaming"), bReplayMusicMutedForStreaming, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("EffectsVolume"), EffectsVolume, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("InterfaceVolume"), InterfaceVolume, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->GetBool(FlickSettingsSection, TEXT("MenuRadioEnabled"), bMenuRadioEnabled, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("FreeCameraLookSensitivity"), FreeCameraLookSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("FreeCameraMoveSensitivity"), FreeCameraMoveSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("ShotMouseSensitivity"), ShotMouseSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("GameplayCameraSensitivity"), GameplayCameraSensitivity, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("GameplayCameraDistance"), GameplayCameraDistance, GGameUserSettingsIni);
	GConfig->GetFloat(FlickSettingsSection, TEXT("GameplayCameraFieldOfView"), GameplayCameraFieldOfView, GGameUserSettingsIni);
	CameraShakeIntensity = FMath::Clamp(CameraShakeIntensity, 0.0f, 1.0f);
	MasterVolume = FMath::Clamp(MasterVolume, 0.0f, 1.0f);
	EffectsVolume = FMath::Clamp(EffectsVolume, 0.0f, 1.0f);
	InterfaceVolume = FMath::Clamp(InterfaceVolume, 0.0f, 1.0f);
	MusicVolume = FMath::Clamp(MusicVolume, 0.0f, 1.0f);
	FreeCameraLookSensitivity = FMath::Clamp(FreeCameraLookSensitivity, 0.0f, 1.0f);
	FreeCameraMoveSensitivity = FMath::Clamp(FreeCameraMoveSensitivity, 0.0f, 1.0f);
	ShotMouseSensitivity = FMath::Clamp(ShotMouseSensitivity, 0.0f, 1.0f);
	GameplayCameraSensitivity = FMath::Clamp(GameplayCameraSensitivity, 0.0f, 1.0f);
	GameplayCameraDistance = FMath::Clamp(GameplayCameraDistance, 0.75f, 1.25f);
	GameplayCameraFieldOfView = FMath::Clamp(GameplayCameraFieldOfView, 40.0f, 70.0f);

	// Older unpartitioned counters mixed training and private results with
	// matchmaking results. Keep those config values untouched, but only load the
	// new playlist counters so career challenges cannot inherit invalid progress.
	LoadPlaylistStats(FlickCasualProfileSection, CasualProfileStats);
	LoadPlaylistStats(FlickCompetitiveProfileSection, CompetitiveProfileStats);
	ProfileStats = CombinePlaylistStats(CasualProfileStats, CompetitiveProfileStats);
	TArray<FString> SavedRecentMatches;
	GConfig->GetArray(FlickProfileSection, TEXT("EligibleRecentMatches"), SavedRecentMatches, GGameUserSettingsIni);
	// Keep the stats format readable by older builds. Link optional portraits by
	// completion time so missing or reordered entries cannot shift the pictures.
	TArray<FString> Portraits;
	GConfig->GetArray(FlickProfileSection, TEXT("RecentPuckPortraits"), Portraits, GGameUserSettingsIni);
	for (const FString& SavedMatch : SavedRecentMatches)
	{
		FFlickProfileMatchRecord Record;
		if (ParseProfileMatchRecord(SavedMatch, Record))
		{
			const FString Prefix = FString::Printf(TEXT("%lld|"), static_cast<long long>(Record.CompletedUnixTime));
			for (const FString& Entry : Portraits)
			{
				if (!Entry.StartsWith(Prefix)) continue;
				FString TypeText, SkinText;
				int32 Type = INDEX_NONE, Skin = INDEX_NONE;
				if (Entry.Mid(Prefix.Len()).Split(TEXT("|"), &TypeText, &SkinText)
					&& LexTryParseString(Type, *TypeText) && LexTryParseString(Skin, *SkinText)
					&& Type >= 0 && Type < FlickPieceArchetypeRules::ArchetypeCount
					&& FlickCosmeticCatalog::GetItems(FlickCosmeticCatalog::PuckCategoryStart + Type).IsValidIndex(Skin))
				{
					Record.PortraitType = static_cast<EFlickPieceArchetype>(Type);
					Record.PortraitSkin = Skin;
				}
				break;
			}
			RecentMatches.Add(Record);
			if (RecentMatches.Num() >= MaxRecentProfileMatches)
			{
				break;
			}
		}
	}
}

void UFlickGameInstance::NotifyFrontendReady()
{
	if (bStartupLoadingScreenConfigured && GetMoviePlayer()->IsMovieCurrentlyPlaying())
	{
		GetMoviePlayer()->StopMovie();
	}
	bStartupLoadingScreenConfigured = false;
}

void UFlickGameInstance::PrepareTravelPresentation(const FString& StatusText)
{
	if (IsRunningCommandlet() || IsRunningDedicatedServer() || !GetMoviePlayer())
	{
		return;
	}
	// Resolve the tip on the game thread before MoviePlayer takes over.
	static const TCHAR* Tips[] = {
		TEXT("Save a replay from the match summary. Trim it later in Replay Theatre."),
		TEXT("In the locker, drag a puck to rotate it and scroll to inspect its finish."),
		TEXT("Hover over a lineup replacement to compare it with the current puck."),
		TEXT("Save your favourite private rules in one of two preset slots."),
		TEXT("Clips keep every camera angle, including free camera.")
	};
	static int32 NextTip = 0;
	const FText Tip = FText::FromString(Tips[NextTip]);
	NextTip = (NextTip + 1) % UE_ARRAY_COUNT(Tips);
	FLoadingScreenAttributes LoadingScreen;
	LoadingScreen.MinimumLoadingScreenDisplayTime = 0.0f;
	LoadingScreen.bAutoCompleteWhenLoadingCompletes = false;
	LoadingScreen.bWaitForManualStop = true;
	LoadingScreen.bMoviesAreSkippable = false;
	LoadingScreen.WidgetLoadingScreen = FlickLoadingScreen::Make(FlickCosmeticCatalog::LoadLoadingScreen(), FText::FromString(StatusText), Tip);
	GetMoviePlayer()->SetupLoadingScreen(LoadingScreen);
	bStartupLoadingScreenConfigured = GetMoviePlayer()->PlayMovie();
}

EFlickPieceArchetype UFlickGameInstance::GetLoadoutPiece(const EFlickTeam Team, const int32 SlotIndex) const
{
	const TArray<EFlickPieceArchetype>* Loadout = Team == EFlickTeam::Player2
		? &Player2Loadout
		: &Player1Loadout;
	return Loadout->IsValidIndex(SlotIndex)
		? (*Loadout)[SlotIndex]
		: EFlickPieceArchetype::Standard;
}

FString UFlickGameInstance::GetClassName(const EFlickLineupPreset Preset) const
{
	const int32 Index = GetClassIndex(Preset);
	return ClassNames.IsValidIndex(Index) ? ClassNames[Index] : GetLineupPresetName(Preset);
}

EFlickLineupPreset UFlickGameInstance::GetLoadoutPreset(const EFlickTeam Team) const
{
	const TArray<EFlickPieceArchetype>& Loadout = Team == EFlickTeam::Player2
		? Player2Loadout
		: Player1Loadout;
	for (const EFlickLineupPreset Preset : {
		EFlickLineupPreset::Balanced,
		EFlickLineupPreset::Power,
		EFlickLineupPreset::Speed,
		EFlickLineupPreset::Control})
	{
		if (Loadout == FlickPieceArchetypeRules::GetPreset(Preset))
		{
			return Preset;
		}
	}
	return EFlickLineupPreset::Custom;
}

EFlickPieceArchetype UFlickGameInstance::GetClassLoadoutPiece(
	const EFlickLineupPreset Preset,
	const int32 SlotIndex) const
{
	const TArray<EFlickPieceArchetype>* Loadout = nullptr;
	switch (Preset)
	{
	case EFlickLineupPreset::Power:
		Loadout = &Class2Loadout;
		break;
	case EFlickLineupPreset::Speed:
		Loadout = &Class3Loadout;
		break;
	case EFlickLineupPreset::Control:
		Loadout = &Class4Loadout;
		break;
	case EFlickLineupPreset::Balanced:
	case EFlickLineupPreset::Custom:
	default:
		Loadout = &Class1Loadout;
		break;
	}
	return Loadout && Loadout->IsValidIndex(SlotIndex)
		? (*Loadout)[SlotIndex]
		: EFlickPieceArchetype::Standard;
}

void UFlickGameInstance::SetSelectedMatchVariant(const EFlickMatchVariant Variant)
{
	SelectedMatchVariant = NormalizeMatchVariant(Variant);
	SaveFrontendSettings();
}

void UFlickGameInstance::CycleLoadoutPiece(
	const EFlickTeam Team,
	const int32 SlotIndex,
	const int32 Direction)
{
	TArray<EFlickPieceArchetype>& Loadout = Team == EFlickTeam::Player2
		? Player2Loadout
		: Player1Loadout;
	if (!Loadout.IsValidIndex(SlotIndex))
	{
		return;
	}

	EFlickPieceArchetype Candidate = Loadout[SlotIndex];
	for (int32 Step = 0; Step < FlickPieceArchetypeRules::ArchetypeCount; ++Step)
	{
		Candidate = FlickPieceArchetypeRules::Cycle(Candidate, Direction);
		if (!Loadout.Contains(Candidate))
		{
			Loadout[SlotIndex] = Candidate;
			break;
		}
	}
	SaveFrontendSettings();
}

void UFlickGameInstance::SetLoadoutPiece(
	const EFlickTeam Team,
	const int32 SlotIndex,
	const EFlickPieceArchetype Archetype)
{
	TArray<EFlickPieceArchetype>& Loadout = Team == EFlickTeam::Player2
		? Player2Loadout
		: Player1Loadout;
	if (!Loadout.IsValidIndex(SlotIndex))
	{
		return;
	}

	const int32 SafeValue = FMath::Clamp(
		static_cast<int32>(Archetype),
		static_cast<int32>(EFlickPieceArchetype::Standard),
		static_cast<int32>(EFlickPieceArchetype::Toppler));
	SetUniqueLoadoutPiece(Loadout, SlotIndex, static_cast<EFlickPieceArchetype>(SafeValue));
	SaveFrontendSettings();
}

void UFlickGameInstance::ApplyLoadoutPreset(
	const EFlickTeam Team,
	const EFlickLineupPreset Preset)
{
	if (Team == EFlickTeam::None || Preset == EFlickLineupPreset::Custom)
	{
		return;
	}

	TArray<EFlickPieceArchetype>& Loadout = Team == EFlickTeam::Player2
		? Player2Loadout
		: Player1Loadout;
	Loadout = FlickPieceArchetypeRules::GetPreset(Preset);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetClassLoadoutPiece(
	const EFlickLineupPreset Preset,
	const int32 SlotIndex,
	const EFlickPieceArchetype Archetype)
{
	TArray<EFlickPieceArchetype>* Loadout = nullptr;
	switch (Preset)
	{
	case EFlickLineupPreset::Power:
		Loadout = &Class2Loadout;
		break;
	case EFlickLineupPreset::Speed:
		Loadout = &Class3Loadout;
		break;
	case EFlickLineupPreset::Control:
		Loadout = &Class4Loadout;
		break;
	case EFlickLineupPreset::Balanced:
	case EFlickLineupPreset::Custom:
	default:
		Loadout = &Class1Loadout;
		break;
	}
	if (!Loadout || !Loadout->IsValidIndex(SlotIndex))
	{
		return;
	}

	const int32 SafeValue = FMath::Clamp(
		static_cast<int32>(Archetype),
		static_cast<int32>(EFlickPieceArchetype::Standard),
		static_cast<int32>(EFlickPieceArchetype::Toppler));
	const auto Before = *Loadout;
	SetUniqueLoadoutPiece(*Loadout, SlotIndex, static_cast<EFlickPieceArchetype>(SafeValue));
	SaveFrontendSettings();
	if (Before != *Loadout)
		if (auto* A = GetSubsystem<UFlickAchievementSubsystem>()) A->RecordCustomLineup();
}

void UFlickGameInstance::SetAimGuideEnabled(const bool bEnabled)
{
	bAimGuideEnabled = bEnabled;
	SaveFrontendSettings();
}

void UFlickGameInstance::SetImpactEffectsEnabled(const bool bEnabled)
{
	bImpactEffectsEnabled = bEnabled;
	SaveFrontendSettings();
}

void UFlickGameInstance::SetControlOverviewEnabled(const bool bEnabled)
{
	bControlOverviewEnabled = bEnabled;
	SaveFrontendSettings();
}

void UFlickGameInstance::SetBotDifficulty(const EFlickBotDifficulty Difficulty)
{
	const int32 SafeValue = FMath::Clamp(
		static_cast<int32>(Difficulty),
		static_cast<int32>(EFlickBotDifficulty::Easy),
		static_cast<int32>(EFlickBotDifficulty::Expert));
	BotDifficulty = static_cast<EFlickBotDifficulty>(SafeValue);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetCameraShakeIntensity(const float Intensity)
{
	CameraShakeIntensity = FMath::Clamp(Intensity, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetReplayMusicMutedForStreaming(const bool bMuted)
{
	bReplayMusicMutedForStreaming = bMuted;
	SaveFrontendSettings();
}

void UFlickGameInstance::SetMasterVolume(const float Volume)
{
	MasterVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetEffectsVolume(const float Volume)
{
	EffectsVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetInterfaceVolume(const float Volume)
{
	InterfaceVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetMusicVolume(const float Volume)
{
	MusicVolume = FMath::Clamp(Volume, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetMenuRadioEnabled(const bool bEnabled)
{
	bMenuRadioEnabled = bEnabled;
	SaveFrontendSettings();
}

void UFlickGameInstance::SetFreeCameraLookSensitivity(const float Sensitivity)
{
	FreeCameraLookSensitivity = FMath::Clamp(Sensitivity, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetFreeCameraMoveSensitivity(const float Sensitivity)
{
	FreeCameraMoveSensitivity = FMath::Clamp(Sensitivity, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetShotMouseSensitivity(const float Sensitivity)
{
	ShotMouseSensitivity = FMath::Clamp(Sensitivity, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetGameplayCameraSensitivity(const float Sensitivity)
{
	GameplayCameraSensitivity = FMath::Clamp(Sensitivity, 0.0f, 1.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetGameplayCameraDistance(const float Distance)
{
	GameplayCameraDistance = FMath::Clamp(Distance, 0.75f, 1.25f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetGameplayCameraFieldOfView(const float InFieldOfView)
{
	GameplayCameraFieldOfView = FMath::Clamp(InFieldOfView, 40.0f, 70.0f);
	SaveFrontendSettings();
}

void UFlickGameInstance::SetClassName(const EFlickLineupPreset Preset, const FString& Name)
{
	const int32 Index = GetClassIndex(Preset);
	if (!ClassNames.IsValidIndex(Index))
	{
		return;
	}
	FString CleanName = Name;
	CleanName.TrimStartAndEndInline();
	ClassNames[Index] = CleanName.IsEmpty()
		? GetLineupPresetName(Preset)
		: CleanName.Left(MaxClassNameLength);
	SaveFrontendSettings();
}

void UFlickGameInstance::RecordCompletedMatch(
	const int32 Points,
	const int32 Knockouts,
	const int32 DoubleKnockouts,
	const int32 Shots,
	const TArray<int32>& AccoladeCounts,
	const bool bWon,
	const bool bDraw,
	const EFlickMatchVariant Variant,
	const int32 PlayersPerTeam,
	const bool bRanked,
	const bool bMatchmade,
	const EFlickPieceArchetype PortraitType,
	const int32 PortraitSkin)
{
	if (!bMatchmade)
	{
		return;
	}
	if(auto* Career=GetSubsystem<UFlickProgressionSubsystem>()) Career->GetXP(); // Snapshot legacy before adding new results.
	FFlickProfileStats& PlaylistStats = bRanked ? CompetitiveProfileStats : CasualProfileStats;
	PlaylistStats.RecordMatch(Points, Knockouts, DoubleKnockouts, Shots, bWon);
	PlaylistStats.RecordAccolades(AccoladeCounts);
	ProfileStats = CombinePlaylistStats(CasualProfileStats, CompetitiveProfileStats);
	FFlickProfileMatchRecord& Record = RecentMatches.InsertDefaulted_GetRef(0);
	Record.CompletedUnixTime = FDateTime::UtcNow().ToUnixTimestamp();
	Record.Variant = NormalizeMatchVariant(Variant);
	Record.PlayersPerTeam = FMath::Clamp(PlayersPerTeam, 1, 3);
	Record.bRanked = bRanked;
	Record.bWon = bWon;
	Record.bDraw = bDraw;
	Record.Points = FMath::Max(0, Points);
	Record.Knockouts = FMath::Max(0, Knockouts);
	Record.DoubleKnockouts = FMath::Max(0, DoubleKnockouts);
	Record.Shots = FMath::Max(0, Shots);
	Record.PortraitType = PortraitType;
	Record.PortraitSkin = PortraitSkin;
	if (RecentMatches.Num() > MaxRecentProfileMatches)
	{
		RecentMatches.SetNum(MaxRecentProfileMatches);
	}
	SaveProfileStats();
}

void UFlickGameInstance::SaveProfileStats() const
{
	SavePlaylistStats(FlickCasualProfileSection, CasualProfileStats);
	SavePlaylistStats(FlickCompetitiveProfileSection, CompetitiveProfileStats);
	TArray<FString> SavedRecentMatches;
	SavedRecentMatches.Reserve(RecentMatches.Num());
	TArray<FString> Portraits;
	for (const FFlickProfileMatchRecord& Record : RecentMatches)
	{
		SavedRecentMatches.Add(SaveProfileMatchRecord(Record));
		if (Record.PortraitSkin != INDEX_NONE)
		{
			Portraits.Add(FString::Printf(TEXT("%lld|%d|%d"), static_cast<long long>(Record.CompletedUnixTime),
				static_cast<int32>(Record.PortraitType), Record.PortraitSkin));
		}
	}
	GConfig->SetArray(FlickProfileSection, TEXT("RecentPuckPortraits"), Portraits, GGameUserSettingsIni);
	GConfig->SetArray(FlickProfileSection, TEXT("EligibleRecentMatches"), SavedRecentMatches, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UFlickGameInstance::SaveFrontendSettings() const
{
	GConfig->SetInt(
		FlickSettingsSection,
		TEXT("SelectedMatchVariant"),
		static_cast<int32>(SelectedMatchVariant),
		GGameUserSettingsIni);
	GConfig->SetArray(
		FlickSettingsSection,
		TEXT("Player1Loadout"),
		SaveLoadout(Player1Loadout),
		GGameUserSettingsIni);
	GConfig->SetArray(
		FlickSettingsSection,
		TEXT("Player2Loadout"),
		SaveLoadout(Player2Loadout),
		GGameUserSettingsIni);
	GConfig->SetArray(FlickSettingsSection, TEXT("Class1Loadout"), SaveLoadout(Class1Loadout), GGameUserSettingsIni);
	GConfig->SetArray(FlickSettingsSection, TEXT("Class2Loadout"), SaveLoadout(Class2Loadout), GGameUserSettingsIni);
	GConfig->SetArray(FlickSettingsSection, TEXT("Class3Loadout"), SaveLoadout(Class3Loadout), GGameUserSettingsIni);
	GConfig->SetArray(FlickSettingsSection, TEXT("Class4Loadout"), SaveLoadout(Class4Loadout), GGameUserSettingsIni);
	GConfig->SetArray(FlickSettingsSection, TEXT("ClassNames"), ClassNames, GGameUserSettingsIni);
	GConfig->SetBool(FlickSettingsSection, TEXT("AimGuideEnabled"), bAimGuideEnabled, GGameUserSettingsIni);
	GConfig->SetBool(FlickSettingsSection, TEXT("ImpactEffectsEnabled"), bImpactEffectsEnabled, GGameUserSettingsIni);
	GConfig->SetBool(FlickSettingsSection, TEXT("ControlOverviewEnabled"), bControlOverviewEnabled, GGameUserSettingsIni);
	GConfig->SetInt(FlickSettingsSection, TEXT("BotDifficulty"), static_cast<int32>(BotDifficulty), GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("CameraShakeIntensity"), CameraShakeIntensity, GGameUserSettingsIni);
	GConfig->SetBool(FlickSettingsSection, TEXT("ReplayMusicMutedForStreaming"), bReplayMusicMutedForStreaming, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("MasterVolume"), MasterVolume, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("EffectsVolume"), EffectsVolume, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("InterfaceVolume"), InterfaceVolume, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("MusicVolume"), MusicVolume, GGameUserSettingsIni);
	GConfig->SetBool(FlickSettingsSection, TEXT("MenuRadioEnabled"), bMenuRadioEnabled, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("FreeCameraLookSensitivity"), FreeCameraLookSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("FreeCameraMoveSensitivity"), FreeCameraMoveSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("ShotMouseSensitivity"), ShotMouseSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("GameplayCameraSensitivity"), GameplayCameraSensitivity, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("GameplayCameraDistance"), GameplayCameraDistance, GGameUserSettingsIni);
	GConfig->SetFloat(FlickSettingsSection, TEXT("GameplayCameraFieldOfView"), GameplayCameraFieldOfView, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
}

void UFlickGameInstance::HandleDemoPlaybackFailure(const UE::Net::TNetResult<EReplayResult>& Result)
{
 Super::HandleDemoPlaybackFailure(Result);
 if (auto* Replays=GetSubsystem<UFlickReplaySubsystem>())
 {
  Replays->PlaybackFailed(TEXT("This replay could not be loaded. It may be damaged or recorded with an incompatible game version."));
  Replays->bReturnToLibrary=true;
 }
 if (UWorld* World=GetWorld()) World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,[this]()
 { UGameplayStatics::OpenLevel(this,FName(TEXT("/Engine/Maps/Entry"))); }));
}
