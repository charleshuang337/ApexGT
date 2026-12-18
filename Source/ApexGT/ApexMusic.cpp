#include "ApexSession.h"
#include "Decoders/VorbisAudioInfo.h"
#include "Interfaces/IAudioFormat.h"
#include "Misc/FileHelper.h"

namespace Apex
{
// Retain compressed tracks and the decoder states. No file-system access,
// allocations per sample or synchronous track loads during a race.
struct FMusicDeck
{
    struct FTrack {
        FString Key;
        TArray<uint8> Bytes;
        TUniquePtr<FVorbisAudioInfo> Decoder;
        int Frames=0,Read=0;
        double Gain=0;
        bool Announced=false;
    };
    TArray<FTrack> Bank;
    TArray<int16> Samples;
    int Chosen[2]={-1,-1};
    bool Ready=false;
};
void FMix::LoadMusic(const A& List)
{
    if(!Motor&&!Capture)return;
    LoadVorbisLibraries();
    Deck=MakeShared<FMusicDeck>();
    if(List.IsEmpty()||List.Num()>48)return;
    Deck->Bank.SetNum(List.Num());
    Deck->Samples.Reserve(2*9600);MusicBed.Reserve(2*9600);
    for(int j=0;j<List.Num();j++){
        const auto Track=At(List,j);
        auto& S=Deck->Bank[j];
        S.Key=Str(Track,"key");
        if(S.Key.IsEmpty()||S.Key.Len()>32||S.Key.Contains("/")||S.Key.Contains("\\")||S.Key.Contains(":")||S.Key.Contains("."))return;
        const auto Path=DataPath(TEXT("Music/")+S.Key+TEXT(".bin"));
        if(!FFileHelper::LoadFileToArray(S.Bytes,*Path)||S.Bytes.Num()<4096||
            FMemory::Memcmp(S.Bytes.GetData(),"OggS",4))return;
        S.Decoder=MakeUnique<FVorbisAudioInfo>();
        FSoundQualityInfo Info{};
        if(!S.Decoder->ReadCompressedInfo(S.Bytes.GetData(),S.Bytes.Num(),&Info)||
            Info.SampleRate!=48000||Info.NumChannels!=2||Info.SampleDataSize<192000)return;
        S.Frames=int(Info.SampleDataSize/4);
        if(FMath::Abs(S.Frames-I(Track,"samples"))>1024)return;
    }
    Deck->Ready=true;
    UE_LOG(LogTemp,Display,TEXT("APEX MUSIC %d stereo tracks ready"),Deck->Bank.Num());
}
bool FMix::MusicReady() const
{
    return Deck&&Deck->Ready;
}
void FMix::PositionMusicForTest(int Index,int Tail)
{
    if(!Capture||!MusicReady()||!Deck->Bank.IsValidIndex(Index))return;
    auto& Track=Deck->Bank[Index];
    Track.Read=FMath::Clamp(Track.Frames-Tail,0,Track.Frames-1);
    Track.Decoder->SeekToFrame(uint32(Track.Read));
    Track.Announced=false;
}
bool FMix::ReadMusic(const J& Frame,int Count)
{
    if(!MusicReady())return false;
    const auto Mode=Obj(Frame,"music");
    const int Request=I(Mode,"index",-1);
    if(!Deck->Bank.IsValidIndex(Request))return false;
    const bool Playing=Yes(Mode,"on")&&!Yes(Frame,"muted")&&!Yes(Mode,"paused");
    const double Target=Playing?Sat(Num(Mode,"volume")*.01):0.;
    const int Group=Str(Mode,"channel")=="race"?1:0;
    auto& Chosen=Deck->Chosen[Group];
    if(Chosen!=Request){
        auto& Switch=Deck->Bank[Request];
        if(Switch.Read&&Switch.Gain<=.002){
            Switch.Decoder->SeekToFrame(0);
            Switch.Read=0; Switch.Announced=false;
        }
        Chosen=Request;
    }
    bool HasAudio=false;
    for(int j=0;j<Deck->Bank.Num();j++){
        auto& Track=Deck->Bank[j];
        const double Goal=j==Request?Target:0.;
        if(Goal<=0.&&Track.Gain<.00004){
            Track.Gain=0;
            continue;
        }
        if(!HasAudio){
            MusicBed.SetNumUninitialized(Count*2,EAllowShrinking::No);
            FMemory::Memzero(MusicBed.GetData(),MusicBed.Num()*sizeof(float));
            Deck->Samples.SetNumUninitialized(Count*2,EAllowShrinking::No);
            HasAudio=true;
        }
        const int Take=FMath::Min(Count,Track.Frames-Track.Read);
        if(Take>0){
            Track.Decoder->ReadCompressedData(reinterpret_cast<uint8*>(Deck->Samples.GetData()),false,uint32(4*Take));
            Track.Read+=Take;
        }
        if(j==Request&&Playing&&Track.Read>=Track.Frames-23040&&!Track.Announced){
            Track.Announced=true;
            NextSong=TEXT("audioEnd:")+Track.Key;
        }
        const double Delta=(Goal-Track.Gain)/double(FMath::Max(Count,Goal>0.?6400:Playing?3900:1050));
        for(int k=0;k<Count;++k){
            Track.Gain+=Delta;
            if(k<Take){
                MusicBed[2*k]+=float(Deck->Samples[2*k]*Track.Gain/32768.);
                MusicBed[2*k+1]+=float(Deck->Samples[2*k+1]*Track.Gain/32768.);
            }
        }
        if(Track.Read>=Track.Frames)Track.Gain=0.;
    }
    MusicSeconds=Deck->Bank[Request].Read/48000.;
    MusicGain=Deck->Bank[Request].Gain;
    // Five windows of the actual mixed stereo bed for the header meter.
    for(int j=0;j<5;j++){
        const int A0=j*Count/5,B0=(j+1)*Count/5;
        double Energy=0.;
        if(HasAudio)for(int k=A0;k<B0;k++)Energy+=FMath::Square(MusicBed[2*k])+FMath::Square(MusicBed[2*k+1]);
        const double Rms=FMath::Sqrt(Energy/FMath::Max(1,2*(B0-A0)));
        const float Value=float(FMath::Min(1.,Rms*Duck*11.));
        MusicMeter[j]+=(Value-MusicMeter[j])*(Value>MusicMeter[j]?.62f:.14f);
    }
    return HasAudio;
}
}
