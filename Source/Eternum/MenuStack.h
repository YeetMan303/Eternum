#pragma once
#include "CoreMinimal.h"

// Menu navigation and modal state, free of Slate so it can be tested on its own.
struct FEternumMenuStack
{
    struct FEntry
    {
        FName Screen;
        int32 Focus=0;
    };
    TArray<FEntry> Entries;

    bool IsEmpty() const {return Entries.IsEmpty();}
    FName Top() const {return Entries.IsEmpty()?NAME_None:Entries.Last().Screen;}
    // A screen is never stacked twice: reopening it unwinds to the existing entry and its focus.
    void Open(FName Screen)
    {
        for(int32 i=0;i<Entries.Num();i++)
            if(Entries[i].Screen==Screen){Entries.SetNum(i+1);return;}
        Entries.Add({Screen,0});
    }
    void Back(){if(!Entries.IsEmpty())Entries.Pop();}
    int32 Focus() const {return Entries.IsEmpty()?0:Entries.Last().Focus;}
    void SetFocus(int32 Value){if(!Entries.IsEmpty())Entries.Last().Focus=Value;}
};

enum class EMenuModal : uint8 {Confirm,Error,Loading};

struct FMenuModal
{
    EMenuModal Kind=EMenuModal::Confirm;
    FString Title;
    FString Body;
    TFunction<void()> OnConfirm;
    // 0 is confirm, 1 is cancel.
    int32 Focus=0;
};

struct FMenuModals
{
    TArray<FMenuModal> Queue;

    bool IsEmpty() const {return Queue.IsEmpty();}
    FMenuModal* Current(){return Queue.IsEmpty()?nullptr:&Queue[0];}
    void Show(FMenuModal Modal)
    {
        for(const FMenuModal& Other:Queue)
            if(Other.Kind==Modal.Kind && Other.Title==Modal.Title && Other.Body==Modal.Body)return;
        if(Modal.Kind==EMenuModal::Loading)Queue.Insert(MoveTemp(Modal),0);
        else Queue.Add(MoveTemp(Modal));
    }
    // A loading modal cannot be dismissed by the player.
    void Resolve(bool bConfirmed)
    {
        if(Queue.IsEmpty() || Queue[0].Kind==EMenuModal::Loading)return;
        TFunction<void()> Action=bConfirmed?MoveTemp(Queue[0].OnConfirm):TFunction<void()>();
        Queue.RemoveAt(0);
        if(Action)Action();
    }
    void FinishLoading()
    {
        Queue.RemoveAll([](const FMenuModal& Modal){return Modal.Kind==EMenuModal::Loading;});
    }
};
