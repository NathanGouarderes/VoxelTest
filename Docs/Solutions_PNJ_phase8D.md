# Solutions — phase 8D

Toutes ces solutions ont été compilées et testées, puis retirées du code.

## 1. Oui, non, oui, non

- a) **Entendu** : 400 cm, la limite est 800.
- b) **Pas entendu** : la voix basse porte à 300 cm.
- c) **Remarqué.** A ne te voit pas, tu es dans son dos. Mais B regarde vers A, donc vers toi, et tu es à 550 cm de lui. Se cacher derrière l'un ne
  cache pas de l'autre.
- d) **Pas remarqué**, alors que tu es à 4 m. Pour A, le cosinus vaut 75 / 407 = 0,18 : il en faut plus de 0,5 (60°). Pour B, c'est symétrique.
  C'est de côté que l'on écoute le mieux.

## 2. Un nom que la phrase ne dit pas

Pour `FledFamily`, l'objet du fait est l'enfant laissé derrière. La phrase simple dit : « Simon s'est enfui en laissant les siens. » Elle ne nomme pas cet
enfant, et le modèle ne peut pas le deviner. Sans cette ligne, **toutes** les répliques sur une fuite seraient refusées : « Lucas n'est plus nommé ».
C'est arrivé aux trois modèles, sur la même scène.

## 3. Une bulle vide

Une réplique refusée est une chaîne **vide** dans `OutLines`, pour que les autres gardent leur place. `IsValidIndex` est donc vrai, et le texte vide est
envoyé : le joueur voit une étiquette vide au-dessus de la tête pendant 5 secondes, seulement quand le contrôle a refusé cette réplique. Il manque :

```cpp
&& !(*Written)[Line].IsEmpty()
```

## 4. Deux mots

```cpp
TEXT("ampoule"), TEXT("lightbulb"),   // dans la liste Modern
```

La comparaison se fait mot entier contre mot entier, en minuscules. « Ampoules » passerait encore : ajoute-le si tu le veux.

## 5. Déjà dit

Dans la dernière boucle de `CheckAnswer`, juste après l'appel de `CheckLine` (`LineWhy` n'est plus `const`) :

```cpp
FString LineWhy = CheckLine(i, Text);
if (LineWhy.IsEmpty() && OutLines.Contains(Text) && Text != SimpleLine(S, i, Language))
{
	LineWhy = FString::Printf(TEXT("replique %d : deja dit"), i + 1);
}
```

La dernière condition compte : « Ça ne m'étonne pas. » peut répondre deux fois dans la même conversation, c'est la simulation qui l'a voulu.

## 6. L'acte inventé

Les données, avant `TalkPromptIn` (avec `#include "Sim/SimTalk.h"`) :

```cpp
struct FTalkPromptDeed { TArray<const TCHAR*> Words; TArray<EFactType> Types; };
const TArray<FTalkPromptDeed> TalkPromptDeeds = {
	{ { TEXT("mort"), TEXT("morte"), TEXT("tué"), TEXT("tuée"), TEXT("enterré") }, { EFactType::Death, EFactType::Killed } },
	{ { TEXT("marié"), TEXT("mariée"), TEXT("mariés"), TEXT("mariage"), TEXT("noces") }, { EFactType::Marriage, EFactType::DefiedFamily, EFactType::UnrecognisedCouple } },
	{ { TEXT("disputé"), TEXT("disputée"), TEXT("disputés"), TEXT("dispute"), TEXT("fâché"), TEXT("fâchée"), TEXT("querelle") }, { EFactType::HeirQuarrel } } };
```

Le contrôle, dans la boucle sur les mots, avant celui des mots modernes :

```cpp
for (const FTalkPromptDeed& D : TalkPromptDeeds)
{
	if (TalkPromptIn(Lower, D.Words) && !S.Facts.ContainsByPredicate([&D](const FTalkFact& F) { return D.Types.Contains((EFactType)F.Type); }))
	{
		return FString::Printf(TEXT("acte invente : %s"), *Word);
	}
}
```

Limite : il compare à la **scène**, pas à la réplique. Si un vrai mort est cité plus loin, un mort inventé ici passe encore. Et une tournure comme « mort de
rire » est refusée à tort : elle garde sa phrase simple, ce qui ne coûte rien.

## Le fichier de test complet

```cpp
#include "Misc/AutomationTest.h"
#include "Talk/NpcTalkSubsystem.h"
#include "Talk/TalkSamples.h"
#include "Talk/TalkScene.h"
#include "Sim/SimTalk.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	// La réponse d'un modèle qui recopie chaque phrase simple, sauf la réplique Line.
	FString ExoAnswer(const FTalkScene& S, int32 Line, const FString& Text)
	{
		FString Out = TEXT("{\"lignes\":[");
		for (int32 i = 0; i < S.Lines.Num(); ++i)
		{
			const FString T = i == Line ? Text : TalkText::SimpleLine(S, i, ETalkLanguage::French);
			Out += FString::Printf(TEXT("%s{\"qui\":%d,\"texte\":\"%s\"}"), i ? TEXT(",") : TEXT(""), S.Lines[i].Who, *T.Replace(TEXT("\""), TEXT("\\\"")));
		}
		return Out + TEXT("]}");
	}
	// La raison du refus ; vide : tout est accepté.
	FString ExoWhy(const FTalkScene& S, int32 Line, const FString& Text)
	{
		TArray<FString> Lines;
		FString Why;
		TalkText::CheckAnswer(S, ETalkLanguage::French, ExoAnswer(S, Line, Text), Lines, Why);
		return Why;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FExo8DTest, "VoxelSim.Exo.Dialogue", EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)
bool FExo8DTest::RunTest(const FString&)
{
	using namespace TalkHearing;
	// 1. Entendre, être remarqué
	auto NoWall = []() { return false; };
	const FVector Mouth(0, 0, 155), Ear(400, 0, 155);
	TestTrue(TEXT("1a"), CanHear(Mouth, Ear, EVoice::Normal, NoWall));
	TestFalse(TEXT("1b"), CanHear(Mouth, Ear, EVoice::Low, NoWall));
	const FVector2D A(0, 0), B(150, 0);
	TestTrue(TEXT("1c"), IsNoticed(A, B, FVector2D(-400, 0)));
	TestFalse(TEXT("1d"), IsNoticed(A, B, FVector2D(75, -400)));

	// 4. Un mot moderne de plus
	const FTalkScene S = TalkSamples::Make(19);
	TestTrue(TEXT("4"), ExoWhy(S, 0, TEXT("Tiens, une ampoule.")).Contains(TEXT("mot moderne")));

	// 5. Le modèle se répète
	const FString First = TalkText::SimpleLine(S, 0, ETalkLanguage::French);
	TestTrue(TEXT("5"), ExoWhy(S, 2, First).Contains(TEXT("deja dit")));

	// 6. Un acte inventé
	int32 Refused = INDEX_NONE;
	for (int32 i = 0; i < S.Lines.Num(); ++i) { if (S.Lines[i].Topic == ETalkTopic::Fact && S.Facts[S.Lines[i].Fact].Type == (uint8)EFactType::RefusedHelp) { Refused = i; } }
	TestTrue(TEXT("6 : la dispute"), ExoWhy(S, Refused, TEXT("On s'est disputé avec Édouard Cordier.")).Contains(TEXT("acte invente")));
	for (int32 k = 0; k < TalkSamples::Num; ++k)
	{
		const FTalkScene X = TalkSamples::Make(k);
		if (X.Facts.ContainsByPredicate([](const FTalkFact& F) { return F.Subject.bPlayer; })) { continue; }
		TestEqual(FString::Printf(TEXT("6 : la phrase simple passe (%d)"), k), ExoWhy(X, INDEX_NONE, FString()), FString());
	}
	return true;
}

#endif
```
