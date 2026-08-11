#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Toolkits/AssetEditorToolkit.h"
#include "Udon/RedUdonVM.h"

class SDockTab;
class STextBlock;
class STableViewBase;
class FToolBarBuilder;
class URedUdonBehaviourComponent;
template<typename ItemType> class SListView;
template<typename ItemType> class STreeView;
template<typename OptionType> class SComboBox;
class SSearchableComboBox;
class SCheckBox;
class SWidgetSwitcher;
class IDetailsView;
class IStructureDetailsView;
class FStructOnScope;

struct FRedUdonEditorInstruction
{
	int32 Address = 0;
	FString Opcode;
	FString Operand;
	FString Comment;
	FString EntryPointLabel;
	bool bUnsupportedExtern = false;
};

struct FRedUdonEditorHeapRow
{
	int32 Address = 0;
	FName Symbol;
	FName Type;
	FString InitialValue;
};

struct FRedUdonEditorDebugTarget
{
	FString Label;
	TWeakObjectPtr<URedUdonBehaviourComponent> Component;
};

struct FRedUdonEditorBreakpoint
{
	int32 Address = 0;
	FString EntryPoint;
	bool bEnabled = true;
	bool bEditor = false;
	bool bMCP = false;
};

struct FRedUdonEditorEventRow
{
	uint64 Id = 0;
	uint64 ParentId = 0;
	double SortTime = 0.0;
	int32 DispatchAddress = INDEX_NONE;
	FString Time;
	FString State;
	FString Event;
	FString Source;
	FString Count;
	FString Dispatcher;
	FString Detail;
};

struct FRedUdonEditorValueNode
{
	FString Address;
	FString Name;
	FString Type;
	FString Value;
	FRedUdonValue RuntimeValue;
	bool bHasRuntimeValue = false;
	TArray<TSharedPtr<FRedUdonEditorValueNode>> Children;
};

class FRedUdonProgramEditor final : public FAssetEditorToolkit
{
public:
	virtual																		~FRedUdonProgramEditor				() override;
	static	void																FocusRuntimeBreakpoint				(URedUdonBehaviourComponent* Component, int32 Address);
	static	void																RefreshOpenEditorsForProgram		(class URedUdonProgram* ChangedProgram);
	static	void																RefreshAllOpenEditors				();
			void																InitEditor							(EToolkitMode::Type Mode, const TSharedPtr<IToolkitHost>& ToolkitHost, class URedUdonProgram* Program);

	virtual void																RegisterTabSpawners					(const TSharedRef<FTabManager>& TabManager) override;
	virtual void																UnregisterTabSpawners				(const TSharedRef<FTabManager>& TabManager) override;
	virtual FName																GetToolkitFName						() const override;
	virtual FText																GetBaseToolkitName					() const override;
	virtual FText																GetToolkitName						() const override;
	virtual FString																GetWorldCentricTabPrefix			() const override;
	virtual FLinearColor														GetWorldCentricTabColorScale		() const override;

private:
			TSharedRef<SDockTab>												SpawnDisassemblyTab					(const FSpawnTabArgs& Args);
			TSharedRef<SDockTab>												SpawnHeapTab						(const FSpawnTabArgs& Args);
			TSharedRef<SDockTab>												SpawnDebuggerTab					(const FSpawnTabArgs& Args);
			TSharedRef<SDockTab>												SpawnBreakpointsTab					(const FSpawnTabArgs& Args);
			TSharedRef<SDockTab>												SpawnEventHistoryTab				(const FSpawnTabArgs& Args);
			TSharedRef<ITableRow>												GenerateInstructionRow				(TSharedPtr<FRedUdonEditorInstruction> Item, const TSharedRef<STableViewBase>& OwnerTable);
			TSharedRef<ITableRow>												GenerateHeapRow						(TSharedPtr<FRedUdonEditorHeapRow> Item, const TSharedRef<STableViewBase>& OwnerTable);
			TSharedRef<ITableRow>												GenerateBreakpointRow				(TSharedPtr<FRedUdonEditorBreakpoint> Item, const TSharedRef<STableViewBase>& OwnerTable);
			TSharedRef<ITableRow>												GenerateEventHistoryRow				(TSharedPtr<FRedUdonEditorEventRow> Item, const TSharedRef<STableViewBase>& OwnerTable);
			TSharedRef<ITableRow>												GenerateValueNodeRow				(TSharedPtr<FRedUdonEditorValueNode> Item, const TSharedRef<STableViewBase>& OwnerTable);
			void																GetValueNodeChildren				(TSharedPtr<FRedUdonEditorValueNode> Item, TArray<TSharedPtr<FRedUdonEditorValueNode>>& OutChildren) const;
			TSharedRef<SWidget>													GenerateEventWidget					(TSharedPtr<FString> Item) const;
			TSharedRef<SWidget>													GenerateDebugTargetWidget			(TSharedPtr<FRedUdonEditorDebugTarget> Item) const;
			void																FillDebuggerToolbar					(FToolBarBuilder& ToolbarBuilder);
			void																OnEventSelected						(TSharedPtr<FString> Item, ESelectInfo::Type SelectionType);
			void																OnEventComboOpening					();
			void																OnInstructionSearchTextChanged		(const FText& SearchText);
			void																RefreshInstructionFilter			();
			void																OnHeapSearchTextChanged			(const FText& SearchText);
			void																RefreshHeapFilter					();
			void																OnHeapRowSelected					(TSharedPtr<FRedUdonEditorHeapRow> Item, ESelectInfo::Type SelectionType);
			void																OnStackValueSelected				(TSharedPtr<FRedUdonEditorValueNode> Item, ESelectInfo::Type SelectionType);
			void																ShowHeapValueDetails				(const FRedUdonValue* Value);
			void																ShowStackValueDetails				(const FRedUdonValue* Value);
			void																RefreshValueInspectors				();
			void																OnDebugTargetSelected				(TSharedPtr<FRedUdonEditorDebugTarget> Item, ESelectInfo::Type SelectionType);
			void																RefreshDebugTargets					();
			void																OnInstructionDoubleClicked			(TSharedPtr<FRedUdonEditorInstruction> Item);
			void																HandleRuntimeReady					(URedUdonBehaviourComponent* Component);
			void																HandleRuntimeBreakpoint			(URedUdonBehaviourComponent* Component, int32 Address);
			void																ApplyBreakpointsToProgram			();
			void																RefreshBreakpointRows				();
			void																SetBreakpointEnabled				(ECheckBoxState State, TSharedPtr<FRedUdonEditorBreakpoint> Item);
			void																RemoveBreakpoint					(TSharedPtr<FRedUdonEditorBreakpoint> Item);
			void																SetAllBreakpointsEnabled			(bool bEnabled);
			void																ClearMCPBreakpoints					();
			void																ClearAllMCPBreakpointsGlobally		();
			void																ClearAllEditorBreakpointsGlobally	();
			void																ClearAllBreakpoints					();
			void																OpenBreakpointsTab					();
			void																RefreshEventHistory					();
			bool																TickEventHistory					(float DeltaTime);
			void																ClearEventHistory					();
			void																FocusInstruction					(int32 Address);
			void																StartDebugging						();
			bool																CanStartSimulation					() const;
			void																PauseDebugging						();
			void																StepDebugging						();
			void																ContinueDebugging					();
			void																StopDebugging						();
			void																RefreshDebugger					();
			bool																CanControlDebugging					() const;
			bool																CanPauseDebugging					() const;
			FText																GetStatusText						() const;
			FText																GetToolbarStatusText				() const;
			FSlateColor															GetToolbarStatusColor				() const;
			FText																GetStackText						() const;
			FText																GetSelectedEventText				() const;
			FText																GetSelectedDebugTargetText			() const;
			FText																GetInstructionFilterSummary			() const;
			FText																GetHeapFilterSummary				() const;
			FString																GetHeapValue						(const FRedUdonEditorHeapRow& Row) const;
			const FRedUdonVM&													GetActiveVM							() const;

	static	const	FName														AppIdentifier;
	static	const	FName														DisassemblyTabId;
	static	const	FName														HeapTabId;
	static	const	FName														DebuggerTabId;
	static	const	FName														BreakpointsTabId;
	static	const	FName														EventHistoryTabId;

			TWeakObjectPtr<URedUdonProgram>										Program;
			FRedUdonVM															DebugVM;
			TSet<int32>															Breakpoints;
			TArray<TSharedPtr<FRedUdonEditorInstruction>>						Instructions;
			TArray<TSharedPtr<FRedUdonEditorInstruction>>						FilteredInstructions;
			TArray<TSharedPtr<FRedUdonEditorHeapRow>>							HeapRows;
			TArray<TSharedPtr<FRedUdonEditorHeapRow>>							FilteredHeapRows;
			TArray<TSharedPtr<FString>>											Events;
			TArray<TSharedPtr<FRedUdonEditorDebugTarget>>						DebugTargets;
			TArray<TSharedPtr<FRedUdonEditorBreakpoint>>						BreakpointRows;
			TArray<TSharedPtr<FRedUdonEditorEventRow>>							EventHistoryRows;
			TArray<TSharedPtr<FRedUdonEditorValueNode>>							HeapInspectorRoots;
			TArray<TSharedPtr<FRedUdonEditorValueNode>>							StackValueRoots;
			TSharedPtr<FString>													SelectedEvent;
			TSharedPtr<FRedUdonEditorDebugTarget>								SelectedDebugTarget;
			FText																InstructionSearchText;
			FText																HeapSearchText;
			TSharedPtr<SComboBox<TSharedPtr<FRedUdonEditorDebugTarget>>>		DebugTargetCombo;
			TSharedPtr<SListView<TSharedPtr<FRedUdonEditorInstruction>>>		InstructionList;
			TSharedPtr<SListView<TSharedPtr<FRedUdonEditorHeapRow>>>			HeapList;
			TSharedPtr<STreeView<TSharedPtr<FRedUdonEditorValueNode>>>			HeapInspectorTree;
			TSharedPtr<STreeView<TSharedPtr<FRedUdonEditorValueNode>>>			StackValueTree;
			TSharedPtr<FRedUdonEditorHeapRow>									SelectedHeapRow;
			TSharedPtr<FRedUdonEditorValueNode>									SelectedStackValue;
			TSharedPtr<IStructureDetailsView>									HeapStructureDetailsView;
			TSharedPtr<IStructureDetailsView>									StackStructureDetailsView;
			TSharedPtr<IDetailsView>											HeapObjectDetailsView;
			TSharedPtr<IDetailsView>											StackObjectDetailsView;
			TSharedPtr<FStructOnScope>											HeapValueStruct;
			TSharedPtr<FStructOnScope>											StackValueStruct;
			TSharedPtr<SWidgetSwitcher>											HeapDetailsSwitcher;
			TSharedPtr<SWidgetSwitcher>											StackDetailsSwitcher;
			TSharedPtr<SListView<TSharedPtr<FRedUdonEditorBreakpoint>>>			BreakpointList;
			TSharedPtr<SListView<TSharedPtr<FRedUdonEditorEventRow>>>			EventHistoryList;
			FDelegateHandle														RuntimeReadyHandle;
			FTSTicker::FDelegateHandle											EventHistoryTickerHandle;
};
