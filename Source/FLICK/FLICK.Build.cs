// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class FLICK : ModuleRules
{
	public FLICK(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "PhysicsCore", "OnlineSubsystem", "OnlineSubsystemUtils", "HTTP", "Json" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "MoviePlayer", "ImageCore", "RenderCore", "Steamworks", "ProceduralMeshComponent", "EngineSettings" });
		PrivateDependencyModuleNames.AddRange(new string[] { "NetworkReplayStreaming", "LocalFileNetworkReplayStreaming", "AssetRegistry" });
		RuntimeDependencies.Add("$(ProjectDir)/Content/UI/FlickKnockoutWordmark.svg", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/UI/Banners/*.png", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/UI/Avatar borders/*.png", StagedFileType.NonUFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/FirstContact/*.film", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/Playlist/*.film", StagedFileType.UFS);
		RuntimeDependencies.Add("$(ProjectDir)/Content/UI/Loading/*.jpg", StagedFileType.UFS);
		PublicDefinitions.Add("WITH_FLICK_STEAMWORKS=1");
		
	}
}
