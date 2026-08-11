// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class RedUnityImporter : ModuleRules
{
	public RedUnityImporter(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivatePCHHeaderFile = "RbmkUnityImporterPCH.h";

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"MovieScene",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"RenderCore",
				"Projects",
				"LevelSequence",
				"MovieScene",
				"Sequencer",
				"BlueprintGraph",
			}
		);
		// Imported assets and world components reference runtime Udon types.
		PublicDependencyModuleNames.Add("RedUnityGame");

		PublicIncludePaths.Add(ModuleDirectory);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"UnrealEd",
				"InputCore",
				"MeshDescription",
				"StaticMeshDescription",
				"MaterialEditor",
				"MaterialUtilities",
				"zlib",
				"LZO",
				"LZX",
				"RedImage",
				"EditorSubsystem",
				"RedUELegacyRuntime",
				"KismetCompiler",
				"AssetDefinition",
				"Kismet",
				"PropertyEditor",
				"MovieSceneTracks",
				"MovieSceneTools",
				"GraphEditor",
				"ToolMenus",
				"WW2OGG",
				"UEOgg",
				"Vorbis",
				"VorbisFile",
				"AudioEditor",
				"AudioMixer",
				"MediaAssets",
				"AssetRegistry",
				"BSPUtils", "BlueprintEditorLibrary",
				"Json",
				"LevelEditor",
				"ModelContextProtocolEngine"
			}
		);
	}
}
