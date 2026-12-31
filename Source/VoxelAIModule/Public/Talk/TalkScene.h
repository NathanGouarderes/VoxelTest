#pragma once

#include "CoreMinimal.h"
#include "Sim/SimHeard.h"
#include "TalkScene.generated.h"

struct FSimWorld;
struct FSimScene;
struct FSimFact;

// =====================================================================
//  PNJ, phase 8D : ce qu'un joueur peut entendre d'une conversation.
//
//  La simulation a DEJA decide qui a dit quoi (FSimScene). Ici on en fait une scene lisible sans la simulation : prenoms,
//  humeur, faits, liste des repliques. Elle peut voyager jusqu'a un client. Puis un « ecrivain » en tire des phrases :
//  tout de suite des phrases simples (TalkText), plus tard celles d'un modele de langage (NpcLlm). Le texte ne revient
//  JAMAIS dans la simulation.
// =====================================================================
UENUM()
enum class ETalkLanguage : uint8 { French, English };

UENUM()
enum class ETalkTopic : uint8
{
	Greet,       // bonjour
	Fact,        // une nouvelle
	React,       // ce que l'autre en pense
	Small,       // la saison, le temps
	Mood,        // comment il va
	Land,        // les champs et les recoltes
	Count
};

// Quelqu'un dont on parle.
USTRUCT()
struct FTalkName
{
	GENERATED_BODY()

	UPROPERTY() uint32 Id = 0;           // 0 : personne
	UPROPERTY() uint16 First = 0;
	UPROPERTY() uint16 Family = 0;
	UPROPERTY() bool bFemale = false;
	UPROPERTY() bool bPlayer = false;    // son nom n'est jamais donne au modele : JOUEUR_1
	UPROPERTY() FString PlayerName;      // joueur seulement ; mis a l'affichage
};

USTRUCT()
struct FTalkPerson
{
	GENERATED_BODY()

	UPROPERTY() FTalkName Name;
	UPROPERTY() uint8 Age = 30;
	UPROPERTY() uint8 Job = 0;           // position dans TalkText::JobName
	UPROPERTY() uint8 Mood = 255;        // EEmotion ; 255 : calme
	UPROPERTY() uint8 MoodCause = 0;     // EFeelingCause
	UPROPERTY() int8  Trait = 0;         // 1 + EPersonalityAxis, negatif si le trait est bas ; 0 : rien de marque
	UPROPERTY() int8  Likes = 0;         // son opinion de l'autre, -100..100
};

USTRUCT()
struct FTalkFact
{
	GENERATED_BODY()

	UPROPERTY() uint8 Type = 0;          // EFactType
	UPROPERTY() uint8 Speaker = 0;
	UPROPERTY() uint8 Degree = 0;        // 0 : je l'ai vu ; 1 : on m'a dit ; 2 : il parait
	UPROPERTY() uint8 Disease = 0;       // Sick, BroughtSickness : position dans la table des maladies
	static constexpr uint16 NoDate = MAX_uint16;             // on ne dit pas quand : la page garde le jour ou on l'a ENTENDU, pas celui du fait
	UPROPERTY() uint16 DaysAgo = 0;
	UPROPERTY() bool bDenied = false;
	UPROPERTY() FTalkName Subject;
	UPROPERTY() FTalkName Object;
	UPROPERTY() FTalkName Source;        // qui le lui a dit ; Id 0 : il l'a vu
};

// Une replique : qui parle, de quoi.
USTRUCT()
struct FTalkLine
{
	GENERATED_BODY()

	UPROPERTY() uint8 Who = 0;
	UPROPERTY() ETalkTopic Topic = ETalkTopic::Greet;
	UPROPERTY() int8 Fact = -1;          // Fact, React : position dans Facts
};

USTRUCT()
struct FTalkScene
{
	GENERATED_BODY()

	UPROPERTY() uint32 Serial = 0;
	UPROPERTY() uint8 Season = 0;        // ESimSeason
	UPROPERTY() uint8 Hour = 12;
	UPROPERTY() bool bField = false;     // au champ ; sinon dans la rue
	UPROPERTY() FTalkPerson Who[2];
	UPROPERTY() TArray<FTalkFact> Facts;
	UPROPERTY() TArray<FTalkLine> Lines; // 2 a 6

	// Phase 11E : un discours. Un seul parle, Who[0]. Une cle de texte par replique ; vide : cette replique est un fait.
	UPROPERTY() TArray<FString> Speech;
	UPROPERTY() FString School;          // celle qu'il montre ; vide : aucune
	UPROPERTY() uint16 Audience = 0;
	bool IsSpeech() const { return Speech.Num() > 0; }

	/** Vaut la peine d'etre ecrite a l'avance : mort, mariage, liaison, dispute, maladie, acte d'un joueur. */
	bool IsImportant() const;
};

namespace TalkScene
{
	constexpr int32 MinLines = 2;
	constexpr int32 MaxLines = 6;        // [D]
	constexpr int32 MaxChars = 160;      // [D] par replique

	/** La simulation -> une scene. Faux si un des deux n'existe plus. PlayerName : le nom d'un joueur, d'apres son dossier. */
	VOXELAIMODULE_API bool Build(const FSimWorld& World, const FSimScene& Source, TFunctionRef<FString(uint32)> PlayerName, FTalkScene& Out);
	/** Phase 11E. Said : le fait raconte par le sermon, ou nul. Lines : ce que la page du joueur gardera, une entree par replique. */
	VOXELAIMODULE_API bool BuildSpeech(const FSimWorld& World, FNpcId Who, const FSimFact* Said, const TArray<FSimHeard>& Lines, int32 Audience, TFunctionRef<FString(uint32)> PlayerName, uint32 Serial, FTalkScene& Out);
	VOXELAIMODULE_API bool NameOf(const FSimWorld& World, uint32 Id, TFunctionRef<FString(uint32)> PlayerName, FTalkName& Out);
	/** Les repliques, dans l'ordre, a partir des faits. */
	VOXELAIMODULE_API void PlanLines(FTalkScene& Scene, bool bLand);
}

namespace TalkText
{
	VOXELAIMODULE_API FString FullName(const FTalkName& Name);
	VOXELAIMODULE_API FString FirstName(const FTalkName& Name);
	VOXELAIMODULE_API FString JobName(uint8 Job, bool bFemale, ETalkLanguage Language);
	/** La phrase simple de cette replique. Toujours la meme pour la meme scene. */
	VOXELAIMODULE_API FString SimpleLine(const FTalkScene& Scene, int32 Line, ETalkLanguage Language);

	/** Ce que l'on demande au modele : deux messages, sans aucun nom de joueur. bFree : un gros modele peut mettre du caractere ;
	 *  un petit a qui on le demande invente, il doit rester sobre. */
	VOXELAIMODULE_API void BuildPrompt(const FTalkScene& Scene, ETalkLanguage Language, FString& OutSystem, FString& OutUser, bool bFree = false);
	/** Le corps JSON complet de la requete (schema de sortie compris). */
	VOXELAIMODULE_API FString BuildRequest(const FTalkScene& Scene, ETalkLanguage Language, const FString& Model, bool bFree = false);

	/** Controle la reponse du modele (16.7), replique par replique. Vrai : tout est bon. Faux : OutWhy dit le premier defaut ; une
	 *  replique refusee est vide dans OutLines (elle garde sa phrase simple), et OutLines est vide si rien n'est a garder.
	 *  Il arrete les noms et les nombres inventes, PAS toutes les erreurs de sens. */
	VOXELAIMODULE_API bool CheckAnswer(const FTalkScene& Scene, ETalkLanguage Language, const FString& Json, TArray<FString>& OutLines, FString& OutWhy);
	/** Tous les prenoms et noms de famille connus. */
	VOXELAIMODULE_API bool IsKnownName(const FString& Word);
	/** Chaque phrase simple existe et se lit, dans les deux langues (test). */
	VOXELAIMODULE_API bool ValidateTables(FString& OutError);
}
