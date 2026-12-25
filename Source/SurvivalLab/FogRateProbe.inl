// Compare isolated inputs through the real state update. Rehearse actual
// movement and the ordinary injury event separately so control, stamina and
// the automatic clinical reveal cannot be mistaken for a pulse response.
if(!InFog())
{
    if(bStartDepot||Elapsed<.7f||Stage)return;
    if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank132"))&&Page==EFogPage::Depot&&V->Slot<0&&
        !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
        TEXT("isolated pulse replay")))return;
    const TCHAR* Cases[]={TEXT("idle"),TEXT("tap"),TEXT("sprint"),TEXT("long"),TEXT("heavy"),TEXT("impact"),TEXT("wounded"),TEXT("aim"),TEXT("tired"),TEXT("walk")};
    for(int I=0;I<UE_ARRAY_COUNT(Cases);++I)
    {
        float Reference[31]={};
        for(const int Hz:{30,120})
        {
            FFogBodyState Test;
            float Peak=Test.Beat,Jump=0,Diff=0,Short=0,End=0,Stop=0;
            for(int F=1;F<=Hz*30;++F)
            {
                const int RunFrames=I==1?Hz/5:I==2?3*Hz:(I==3||I==4||I==9)?10*Hz:0;
                const float Speed=F>RunFrames?0.f:I==9?175.f:540.f;
                const float Seconds=float(F)/Hz;
                const float Drain=FMath::Clamp(FMath::Min(Seconds*6.f,(20.f-Seconds)*6.f),0.f,60.f);
                const float Energy=I==3||I==4||I==8?100.f-Drain:100.f;
                const float Before=Test.Beat;
                Test.Update(1.f/Hz,Energy,Speed,I==7&&Seconds<=10?1.f:0.f,0.f,
                    I==4?1.50f:1.f,I==6?68.f:100.f,(I==5||I==6)?Seconds:100.f);
                if(F==Hz&&(I==3||I==4))Require(Test.Beat>72&&Test.Beat<79,TEXT("pack does not cause an instant surge"));
                if(F==Hz&&I==5)Require(Test.Beat>83,TEXT("hit rises faster than running"));
                if(F==10*Hz&&I==4)Require(Test.Beat>135,TEXT("sustained pack effort still registers"));
                if(F==10*Hz&&I==8)Require(Test.Beat<80,TEXT("spent stamina alone does not imitate running"));
                Peak=FMath::Max(Peak,Test.Beat);
                Jump=FMath::Max(Jump,FMath::Abs(Test.Beat-Before));
                if(F==Hz/10)Short=Test.Beat;
                if(F==3*Hz)End=Test.Beat;
                if(F==21*Hz/5)Stop=Test.Beat;
                if(F%Hz==0)
                {
                    if(Hz==30)Reference[F/Hz]=Test.Beat;
                    else Diff=FMath::Max(Diff,FMath::Abs(Reference[F/Hz]-Test.Beat));
                    UE_LOG(LogTemp,Display,TEXT("FIELD_RATE %s %d %d %.4f"),Cases[I],Hz,F/Hz,Test.Beat);
                }
            }
            UE_LOG(LogTemp,Display,TEXT("RATE_TEST %s %d peak=%.2f jump=%.3f spread=%.3f"),Cases[I],Hz,Peak,Jump,Diff);
            Require(Diff<.65f&&Test.Recorded==FFogBodyState::Points&&FMath::IsFinite(Test.Beat),TEXT("same pulse and strip at both frame rates"));
            if(I==0||I==1)Require(FMath::Abs(Peak-71)<.05f,TEXT("tap and rest leave pulse alone"));
            if(I==2)Require(FMath::Abs(Short-71)<.05f&&End>99&&Stop>95&&Test.Beat<72,TEXT("M10 onset, run and recovery"));
            if(I==6)Require(Test.Beat>77,TEXT("injury remains after initial stress"));
        }
    }
    V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->Level=0;V->MapId=Fog::Lab;
    if(V->Shift==EFogShift::Live)V->CycleShift();
    Advance();Deploy();return;
}
if(!Run||!Run->bReady)return;
auto& Me=Run->Player();
auto& Body=Me.Condition;
if(!Stage)
{
    for(auto& R:S.Runners)if(R.Id&&R.Pilot.IsValid())
    {
        R.Pilot->StopRace();R.Pilot->SetActorTickEnabled(false);R.NextPlan=R.NextSignal=1.e5f;
    }
    Ch->View=ERidgeCamera::Eye;
    SetControlRotation(FRotator(-8,0,0));
    V->SampleCount=-1;V->Expected=0;Advance();return;
}
const int Sec=FMath::FloorToInt(Elapsed);
if(Sec>V->SampleCount)
{
    V->SampleCount=Sec;
    UE_LOG(LogTemp,Display,TEXT("HEART_REPLAY %d %.1f %.1f %.1f %.1f %d"),Sec,Ch->GetVelocity().Size2D(),
        Ch->Vitals->Status.Stamina,Me.Link,Body.Beat,Body.Obscured()?1:0);
    if(Sec==1||Sec==3||Sec==5||Sec==7||Sec==9||Sec==13||Sec==17||Sec==21||Sec==25)
        Capture(*FString::Printf(TEXT("pulse-%02d"),Sec));
    if(Sec==1)Require(Body.Beat<72,TEXT("standing pulse"));
    if(Sec==3)Require(Body.Beat<71.5f,TEXT("turn then tap stays quiet"));
    if(Sec==5)Require(Ch->Sprinting()&&Body.Beat>76,TEXT("actual sprint and work register"));
    if(Sec==13)Require(Ch->GetVelocity().Size2D()<10,TEXT("stopped on ground"));
    if(Sec==17)Require(Me.Link<100&&Me.LastHit>=0&&Body.Beat>84,TEXT("hit registers after stopping"));
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgePulseInspect")))
    {
        if(Sec==17){Require(Body.Obscured(),TEXT("injury waits for inspection"));Press(EKeys::B);}
        if(Sec==20)
        {
            Require(Page==EFogPage::Health&&!Body.Obscured()&&Body.Beat>80,TEXT("inspection exposes a live reading"));
            Capture(TEXT("checked"));Press(EKeys::B);
        }
        if(Sec==25)Require(Page!=EFogPage::Health&&!Body.Obscured()&&Body.Beat<88,TEXT("back to the field with injury and pulse"));
    }
    if(Sec==25)
    {
        Require(Body.Recorded==FFogBodyState::Points&&Me.IsActive()&&Me.Link<100,TEXT("injury survives recovery"));
        EndBench();return;
    }
}
if(Elapsed>1.f&&Elapsed<2.f)SetControlRotation(FRotator(-8,160*FMath::Sin((Elapsed-1.f)*PI),0));
if(Elapsed>=2&&V->Expected==0){SetControlRotation(FRotator(-8,0,0));Inject(EKeys::W,true);V->Expected=1;}
if(Elapsed>=2.2f&&V->Expected==1){Inject(EKeys::W,false);V->Expected=2;}
if(Elapsed>=3.5f&&V->Expected==2){Inject(EKeys::W,true);Press(EKeys::CapsLock);V->Expected=3;}
if(Elapsed>=7.5f&&V->Expected==3){Inject(EKeys::W,false);V->Expected=4;}
if(Elapsed>=15&&V->Expected==4){Run->Tag(0,1,EFogZone::Limb,0,1,INDEX_NONE,FFogBodyState::ArmL);V->Expected=5;}
