#include "Talk/TalkScene.h"
#include "Sim/SimLegend.h"
#include "Sim/SimNames.h"
#include "Sim/SimEmotion.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Policies/CondensedJsonPrintPolicy.h"

// =====================================================================
//  PNJ, phase 8D : ce que l'on demande au modele, et le controle de ce qu'il rend.
//
//  On ne lui demande PAS d'imaginer une conversation. On lui donne, replique par replique, le sens exact (la phrase simple) ;
//  il la redit avec la voix du personnage. Un petit modele tient bien ce role, et le controle peut comparer.
//  Un nom de joueur est une donnee non fiable (il pourrait contenir une consigne) : le modele ne voit que JOUEUR_1.
// =====================================================================
namespace
{
	// Noms prefixes "TalkPrompt" : uniques dans le build unity.
	struct FTalkPromptWord { const TCHAR* Fr; const TCHAR* En; };
	const FTalkPromptWord TalkPromptMoods[] = {
		{ TEXT("joyeux"), TEXT("joyful") }, { TEXT("fier"), TEXT("proud") }, { TEXT("reconnaissant"), TEXT("grateful") }, { TEXT("tendre"), TEXT("affectionate") },
		{ TEXT("soulagé"), TEXT("relieved") }, { TEXT("plein d'espoir"), TEXT("hopeful") }, { TEXT("en deuil"), TEXT("grieving") }, { TEXT("effrayé"), TEXT("afraid") },
		{ TEXT("en colère"), TEXT("angry") }, { TEXT("honteux"), TEXT("ashamed") }, { TEXT("rongé par le remords"), TEXT("full of remorse") }, { TEXT("esseulé"), TEXT("lonely") },
		{ TEXT("envieux"), TEXT("envious") }, { TEXT("jaloux"), TEXT("jealous") }, { TEXT("méprisant"), TEXT("scornful") } };
	static_assert(UE_ARRAY_COUNT(TalkPromptMoods) == (int32)EEmotion::Count, "un mot par emotion");

	// Un trait haut, un trait bas, dans l'ordre d'EPersonalityAxis.
	const FTalkPromptWord TalkPromptTraits[][2] = {
		{ { TEXT("courageux"), TEXT("brave") }, { TEXT("craintif"), TEXT("timid") } },
		{ { TEXT("ambitieux"), TEXT("ambitious") }, { TEXT("sans ambition"), TEXT("easily content") } },
		{ { TEXT("bavard"), TEXT("talkative") }, { TEXT("peu bavard"), TEXT("sparing with words") } },
		{ { TEXT("brusque"), TEXT("gruff") }, { TEXT("doux"), TEXT("gentle") } },
		{ { TEXT("franc"), TEXT("frank") }, { TEXT("rusé"), TEXT("sly") } },
		{ { TEXT("curieux"), TEXT("curious") }, { TEXT("indifférent"), TEXT("incurious") } },
		{ { TEXT("rigoureux"), TEXT("strict") }, { TEXT("insouciant"), TEXT("careless") } },
		{ { TEXT("fidèle"), TEXT("loyal") }, { TEXT("inconstant"), TEXT("fickle") } } };
	static_assert(UE_ARRAY_COUNT(TalkPromptTraits) == (int32)EPersonalityAxis::Count, "deux mots par axe");

	const FTalkPromptWord TalkPromptSeasons[4] = { { TEXT("hiver"), TEXT("winter") }, { TEXT("printemps"), TEXT("spring") }, { TEXT("été"), TEXT("summer") }, { TEXT("automne"), TEXT("autumn") } };

	// La meme scene, ou chaque joueur s'appelle JOUEUR_n. OutReal : les vrais noms, dans l'ordre.
	FTalkScene TalkPromptMask(const FTalkScene& Scene, TArray<FString>& OutReal)
	{
		FTalkScene Copy = Scene;
		TArray<uint32> Ids;
		auto Mask = [&](FTalkName& N)
		{
			if (!N.bPlayer) { return; }
			int32 i = Ids.Find(N.Id);
			if (i == INDEX_NONE) { i = Ids.Add(N.Id); OutReal.Add(TalkText::FirstName(N)); }
			N.PlayerName = FString::Printf(TEXT("JOUEUR_%d"), i + 1);
		};
		for (FTalkPerson& P : Copy.Who) { Mask(P.Name); }
		for (FTalkFact& F : Copy.Facts) { Mask(F.Subject); Mask(F.Object); Mask(F.Source); }
		return Copy;
	}

	FString TalkPromptPerson(const FTalkPerson& P, int32 Index, ETalkLanguage Language)
	{
		const bool bFr = Language == ETalkLanguage::French;
		FString Text = FString::Printf(TEXT("%d = %s, %s, %d %s"), Index, *TalkText::FirstName(P.Name), *TalkText::JobName(P.Job, P.Name.bFemale, Language), P.Age, bFr ? TEXT("ans") : TEXT("years old"));
		Text += bFr ? (P.Name.bFemale ? TEXT(", une femme") : TEXT(", un homme")) : (P.Name.bFemale ? TEXT(", a woman") : TEXT(", a man"));
		if (P.Trait != 0)
		{
			const FTalkPromptWord& W = TalkPromptTraits[(FMath::Abs(P.Trait) - 1) % UE_ARRAY_COUNT(TalkPromptTraits)][P.Trait < 0 ? 1 : 0];
			Text += bFr ? FString::Printf(TEXT(", caractère %s"), W.Fr) : FString::Printf(TEXT(", %s by nature"), W.En);
		}
		if (P.Mood < UE_ARRAY_COUNT(TalkPromptMoods)) { Text += bFr ? FString::Printf(TEXT(", humeur : %s"), TalkPromptMoods[P.Mood].Fr) : FString::Printf(TEXT(", mood: %s"), TalkPromptMoods[P.Mood].En); }
		Text += P.Likes >= 30 ? (bFr ? TEXT(", aime bien l'autre") : TEXT(", fond of the other"))
			: P.Likes <= -20 ? (bFr ? TEXT(", n'aime pas l'autre") : TEXT(", dislikes the other")) : (bFr ? TEXT(", connaît peu l'autre") : TEXT(", neutral to the other"));
		return Text;
	}

	// La place d'une replique : le double de la phrase simple. Un petit modele qui a de la place la remplit d'inventions.
	int32 TalkPromptRoom(const FTalkScene& Scene, int32 Line, ETalkLanguage Language)
	{
		return FMath::Clamp(TalkText::SimpleLine(Scene, Line, Language).Len() * 2, 60, TalkScene::MaxChars);
	}

	struct FTalkPromptToken { FString Text; bool bStart = false; };

	// Coupe en mots ; bStart : premier mot d'une phrase (sa majuscule ne prouve rien).
	void TalkPromptTokens(const FString& Line, TArray<FTalkPromptToken>& Out)
	{
		FString Word;
		bool bStart = true;
		auto Flush = [&]() { if (!Word.IsEmpty()) { Out.Add({ Word, bStart }); bStart = false; Word.Reset(); } };
		for (const TCHAR C : Line)
		{
			if (FChar::IsAlnum(C) || C == TEXT('_')) { Word.AppendChar(C); continue; }
			Flush();
			if (C == TEXT('.') || C == TEXT('!') || C == TEXT('?') || C == TEXT(':') || C == TEXT(';') || C == TEXT('"') || C == 0x2026 || C == 0x00AB || C == 0x201C || C == 0x2014 || C == 0x2013) { bStart = true; }
		}
		Flush();
	}

	bool TalkPromptIn(const FString& Lower, TConstArrayView<const TCHAR*> List)
	{
		for (const TCHAR* W : List) { if (Lower == W) { return true; } }
		return false;
	}

	// Phase 11E : le nom d'une legende ou d'un maitre. Il n'est jamais dans une demande, il ne doit donc jamais revenir.
	bool TalkPromptLegend(const FString& Lower)
	{
		static const TSet<FString> Names = []
		{
			TSet<FString> Out;
			const TSharedPtr<const FLegendBook> Book = LoadDefaultLegends();
			auto Add = [&Out](const FString& Name) { TArray<FTalkPromptToken> Parts; TalkPromptTokens(Name, Parts); for (const FTalkPromptToken& P : Parts) { if (P.Text.Len() > 2) { Out.Add(P.Text.ToLower()); } } };
			if (Book.IsValid()) { for (const FLegendDef& L : Book->Legends) { Add(L.Name); } for (const FMasterDef& M : Book->Masters) { Add(M.Name); } }
			return Out;
		}();
		return Names.Contains(Lower);
	}

	// Phase 11E : la consigne d'un discours. Il recoit l'ecole, le sujet, les faits, le caractere et le public ; il ne decide de rien.
	void TalkPromptSpeech(const FTalkScene& S, ETalkLanguage Language, FString& OutSystem, FString& OutUser)
	{
		const bool bFr = Language == ETalkLanguage::French;
		const FTalkPerson& P = S.Who[0];
		OutSystem = bFr
			? TEXT("Tu donnes sa voix à une personne qui parle devant tout un village du Moyen Âge, dans un jeu. Chaque phrase est donnée avec son sens exact. Dis la même chose autrement, avec ses mots à elle : simple, à voix haute, sans emphase. ")
			  TEXT("Règles : même nombre de répliques, même ordre, « qui » vaut toujours 0. Une phrase courte, deux au plus. N'ajoute aucun événement, aucun nom, aucun nombre, aucune force, aucun dieu. Garde tous les noms cités, et le doute (« on m'a dit »). Aucun mot moderne. Écris en français.")
			: TEXT("You give a voice to one person who speaks before a whole medieval village, in a game. Each line is given with its exact meaning. Say the same thing differently, in their own words: plain, aloud, without pomp. ")
			  TEXT("Rules: same number of lines, same order, \"qui\" is always 0. One short sentence, two at most. Add no event, no name, no number, no strength, no god. Keep every name given, and any doubt (\"I was told\"). No modern word. Write in English.");
		const FString First = TalkText::FirstName(P.Name);
		OutUser = bFr
			? FString::Printf(TEXT("Saison : %s. Public : %d villageois.\n0 = %s, %d ans, %s"), TalkPromptSeasons[S.Season & 3].Fr, (int32)S.Audience, *First, (int32)P.Age, P.Name.bFemale ? TEXT("une femme") : TEXT("un homme"))
			: FString::Printf(TEXT("Season: %s. Audience: %d villagers.\n0 = %s, %d years old, %s"), TalkPromptSeasons[S.Season & 3].En, (int32)S.Audience, *First, (int32)P.Age, P.Name.bFemale ? TEXT("a woman") : TEXT("a man"));
		if (P.Trait != 0)
		{
			const FTalkPromptWord& W = TalkPromptTraits[(FMath::Abs(P.Trait) - 1) % UE_ARRAY_COUNT(TalkPromptTraits)][P.Trait < 0 ? 1 : 0];
			OutUser += bFr ? FString::Printf(TEXT(", caractère %s"), W.Fr) : FString::Printf(TEXT(", %s by nature"), W.En);
		}
		if (!S.School.IsEmpty()) { OutUser += (bFr ? TEXT(", école : ") : TEXT(", school: ")) + SimNameTextIn(bFr ? TEXT("fr") : TEXT("en"), FString::Printf(TEXT("School.%s.The"), *S.School)); }
		OutUser += bFr ? TEXT("\nRépliques :\n") : TEXT("\nLines:\n");
		for (int32 i = 0; i < S.Lines.Num(); ++i) { OutUser += FString::Printf(TEXT("%d. qui 0 : %s\n"), i + 1, *TalkText::SimpleLine(S, i, Language)); }
		OutUser += bFr ? TEXT("Écris ces répliques en français.") : TEXT("Write these lines in English.");
	}

	int32 TalkPromptNumber(const FString& Lower)
	{
		static const TMap<FString, int32> Numbers = {
			{ TEXT("deux"), 2 }, { TEXT("trois"), 3 }, { TEXT("quatre"), 4 }, { TEXT("cinq"), 5 }, { TEXT("six"), 6 }, { TEXT("sept"), 7 }, { TEXT("huit"), 8 }, { TEXT("neuf"), 9 },
			{ TEXT("dix"), 10 }, { TEXT("douze"), 12 }, { TEXT("quinze"), 15 }, { TEXT("vingt"), 20 }, { TEXT("trente"), 30 }, { TEXT("quarante"), 40 }, { TEXT("cinquante"), 50 }, { TEXT("cent"), 100 }, { TEXT("mille"), 1000 },
			{ TEXT("two"), 2 }, { TEXT("three"), 3 }, { TEXT("four"), 4 }, { TEXT("five"), 5 }, { TEXT("seven"), 7 }, { TEXT("eight"), 8 }, { TEXT("nine"), 9 }, { TEXT("ten"), 10 },
			{ TEXT("twelve"), 12 }, { TEXT("fifteen"), 15 }, { TEXT("twenty"), 20 }, { TEXT("thirty"), 30 }, { TEXT("forty"), 40 }, { TEXT("fifty"), 50 }, { TEXT("hundred"), 100 }, { TEXT("thousand"), 1000 } };
		if (const int32* N = Numbers.Find(Lower)) { return *N; }
		return Lower.IsNumeric() ? FCString::Atoi(*Lower) : INDEX_NONE;
	}
}

void TalkText::BuildPrompt(const FTalkScene& Scene, ETalkLanguage Language, FString& OutSystem, FString& OutUser, bool bFree)
{
	TArray<FString> Real;
	const FTalkScene S = TalkPromptMask(Scene, Real);
	if (S.IsSpeech()) { TalkPromptSpeech(S, Language, OutSystem, OutUser); return; }
	const bool bFr = Language == ETalkLanguage::French;
	OutSystem = bFr
		? TEXT("Tu donnes leur voix à deux villageois du Moyen Âge, dans un jeu. Chaque réplique est donnée avec son sens exact. ")
		: TEXT("You give a voice to two medieval villagers in a game. Each line is given with its exact meaning. ");
	if (bFree)
	{
		OutSystem += bFr
			? TEXT("Dis la même chose comme une vraie personne le dirait à voix haute : un français naturel et correct, des mots simples. ")
			  TEXT("Fais sentir son caractère, son humeur et ce qu'il pense de l'autre : un brusque coupe court, un bavard s'exclame, un triste soupire. ")
			  TEXT("Une réponse réagit vraiment à ce qui vient d'être dit. Évite les formules toutes faites et ne répète pas la même tournure. ")
			: TEXT("Say the same thing the way a real person would say it aloud: natural, correct, plain English. ")
			  TEXT("Let the speaker's nature, mood and feeling for the other show: a gruff one is curt, a talkative one exclaims, a sad one sighs. ")
			  TEXT("An answer truly reacts to what was just said. Avoid stock phrases and do not repeat the same turn of phrase. ");
	}
	else
	{
		OutSystem += bFr
			? TEXT("Dis la même chose autrement, avec les mots simples et le ton de celui qui parle : ne recopie pas la phrase. ")
			: TEXT("Say the same thing differently, in plain words and in the tone of the speaker: do not copy the sentence. ");
	}
	OutSystem += bFr
		? TEXT("Règles : même nombre de répliques, même ordre, même « qui ». Une phrase courte, deux au plus. ")
		  TEXT("N'ajoute aucun événement, aucun nom, aucun nombre. Garde tous les noms cités dans la réplique. ")
		  TEXT("Garde le doute (« on m'a dit », « il paraît »). Ils se disent « tu ». Aucun mot moderne, aucun astérisque. Écris en français.")
		: TEXT("Rules: same number of lines, same order, same \"qui\". One short sentence, two at most. ")
		  TEXT("Add no event, no name, no number. Keep every name given in the line. ")
		  TEXT("Keep any doubt (\"I was told\", \"they say\"). No modern word, no asterisk. Write in English.");
	OutUser = bFr ? FString::Printf(TEXT("Saison : %s. Lieu : %s.\n"), TalkPromptSeasons[S.Season & 3].Fr, S.bField ? TEXT("au travail") : TEXT("dans la rue"))
		: FString::Printf(TEXT("Season: %s. Place: %s.\n"), TalkPromptSeasons[S.Season & 3].En, S.bField ? TEXT("at work") : TEXT("in the street"));
	OutUser += TalkPromptPerson(S.Who[0], 0, Language) + TEXT("\n") + TalkPromptPerson(S.Who[1], 1, Language) + TEXT("\n");
	OutUser += bFr ? TEXT("Répliques :\n") : TEXT("Lines:\n");
	for (int32 i = 0; i < S.Lines.Num(); ++i)
	{
		OutUser += FString::Printf(TEXT("%d. qui %d : %s\n"), i + 1, S.Lines[i].Who, *SimpleLine(S, i, Language));
	}
	OutUser += bFr ? TEXT("Écris ces répliques en français.") : TEXT("Write these lines in English.");
}

FString TalkText::BuildRequest(const FTalkScene& Scene, ETalkLanguage Language, const FString& Model, bool bFree)
{
	FString System, User;
	BuildPrompt(Scene, Language, System, User, bFree);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> W = TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&Out);
	W->WriteObjectStart();
	if (!Model.IsEmpty()) { W->WriteValue(TEXT("model"), Model); }
	W->WriteArrayStart(TEXT("messages"));
	W->WriteObjectStart(); W->WriteValue(TEXT("role"), TEXT("system")); W->WriteValue(TEXT("content"), System); W->WriteObjectEnd();
	// Un exemple vaut mieux qu'une consigne pour un petit modele. Ses noms ne sont dans aucune de nos listes : s'ils fuient, on le voit.
	const bool bFr = Language == ETalkLanguage::French;
	W->WriteObjectStart(); W->WriteValue(TEXT("role"), TEXT("user")); W->WriteValue(TEXT("content"), bFr
		? TEXT("Saison : hiver. Lieu : dans la rue.\n0 = Berte, paysanne, 41 ans, une femme, caractère brusque, connaît peu l'autre\n1 = Josse, marchand, 30 ans, un homme, caractère bavard, aime bien l'autre\nRépliques :\n")
		  TEXT("1. qui 0 : Bonjour, Josse.\n2. qui 1 : Anselin a vendu sa vache, on me l'a dit. C'était hier.\n3. qui 0 : Ça ne m'étonne pas.\nÉcris ces répliques en français.")
		: TEXT("Season: winter. Place: in the street.\n0 = Berte, peasant, 41 years old, a woman, gruff by nature, neutral to the other\n1 = Josse, merchant, 30 years old, a man, talkative by nature, fond of the other\nLines:\n")
		  TEXT("1. qui 0 : Good morning, Josse.\n2. qui 1 : Anselin sold the cow, or so I was told. It was yesterday.\n3. qui 0 : That does not surprise me.\nWrite these lines in English.")); W->WriteObjectEnd();
	W->WriteObjectStart(); W->WriteValue(TEXT("role"), TEXT("assistant")); W->WriteValue(TEXT("content"), bFr
		? TEXT("{\"lignes\":[{\"qui\":0,\"texte\":\"Ah, Josse. Bonjour.\"},{\"qui\":1,\"texte\":\"Tu sais quoi ? Il paraît qu'Anselin a vendu sa vache, pas plus tard qu'hier !\"},{\"qui\":0,\"texte\":\"Bah, ça devait bien arriver.\"}]}")
		: TEXT("{\"lignes\":[{\"qui\":0,\"texte\":\"Morning, Josse.\"},{\"qui\":1,\"texte\":\"Have you heard? They say Anselin sold the cow, only yesterday!\"},{\"qui\":0,\"texte\":\"Bah. It was bound to happen.\"}]}")); W->WriteObjectEnd();
	W->WriteObjectStart(); W->WriteValue(TEXT("role"), TEXT("user")); W->WriteValue(TEXT("content"), User); W->WriteObjectEnd();
	W->WriteArrayEnd();
	W->WriteValue(TEXT("temperature"), bFree ? 0.8 : 0.3);
	W->WriteValue(TEXT("top_p"), 0.95);
	W->WriteValue(TEXT("seed"), (int32)(Scene.Serial & 0x7fffffff));
	W->WriteValue(TEXT("max_tokens"), 90 * FMath::Max(Scene.Lines.Num(), 1) + 40);
	W->WriteValue(TEXT("stream"), false);
	W->WriteObjectStart(TEXT("chat_template_kwargs")); W->WriteValue(TEXT("enable_thinking"), false); W->WriteObjectEnd();
	// Le schema fixe la forme : une ligne par replique prevue, avec celui qui parle. Le modele n'ecrit que « texte ».
	W->WriteObjectStart(TEXT("response_format"));
	W->WriteValue(TEXT("type"), TEXT("json_schema"));
	W->WriteObjectStart(TEXT("json_schema"));
	W->WriteValue(TEXT("name"), TEXT("dialogue"));
	W->WriteValue(TEXT("strict"), true);
	W->WriteObjectStart(TEXT("schema"));
	W->WriteValue(TEXT("type"), TEXT("object"));
	W->WriteObjectStart(TEXT("properties"));
	W->WriteObjectStart(TEXT("lignes"));
	W->WriteValue(TEXT("type"), TEXT("array"));
	W->WriteArrayStart(TEXT("prefixItems"));
	for (int32 Row = 0; Row < Scene.Lines.Num(); ++Row)
	{
		const FTalkLine& L = Scene.Lines[Row];
		W->WriteObjectStart();
		W->WriteValue(TEXT("type"), TEXT("object"));
		W->WriteObjectStart(TEXT("properties"));
		W->WriteObjectStart(TEXT("qui")); W->WriteValue(TEXT("const"), (int32)L.Who); W->WriteObjectEnd();
		W->WriteObjectStart(TEXT("texte")); W->WriteValue(TEXT("type"), TEXT("string")); W->WriteValue(TEXT("minLength"), 2); W->WriteValue(TEXT("maxLength"), TalkPromptRoom(Scene, Row, Language)); W->WriteObjectEnd();
		W->WriteObjectEnd();
		W->WriteArrayStart(TEXT("required")); W->WriteValue(TEXT("qui")); W->WriteValue(TEXT("texte")); W->WriteArrayEnd();
		W->WriteValue(TEXT("additionalProperties"), false);
		W->WriteObjectEnd();
	}
	W->WriteArrayEnd();
	W->WriteValue(TEXT("minItems"), Scene.Lines.Num());
	W->WriteValue(TEXT("maxItems"), Scene.Lines.Num());
	W->WriteObjectEnd();
	W->WriteObjectEnd();
	W->WriteArrayStart(TEXT("required")); W->WriteValue(TEXT("lignes")); W->WriteArrayEnd();
	W->WriteValue(TEXT("additionalProperties"), false);
	W->WriteObjectEnd();
	W->WriteObjectEnd();
	W->WriteObjectEnd();
	W->WriteObjectEnd();
	W->Close();
	return Out;
}

bool TalkText::CheckAnswer(const FTalkScene& Scene, ETalkLanguage Language, const FString& Json, TArray<FString>& OutLines, FString& OutWhy)
{
	OutLines.Reset();
	auto Fail = [&](const FString& Why) { OutWhy = Why; OutLines.Reset(); return false; };
	if (Json.Len() > 8192) { return Fail(TEXT("reponse trop longue")); }

	TSharedPtr<FJsonObject> Root;
	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(Json), Root) || !Root.IsValid() || !Root->TryGetArrayField(TEXT("lignes"), Rows)) { return Fail(TEXT("JSON illisible")); }
	if (Rows->Num() != Scene.Lines.Num() || Rows->Num() < (Scene.IsSpeech() ? 1 : TalkScene::MinLines) || Rows->Num() > TalkScene::MaxLines) { return Fail(FString::Printf(TEXT("%d repliques au lieu de %d"), Rows->Num(), Scene.Lines.Num())); }

	TArray<FString> Real;
	const FTalkScene S = TalkPromptMask(Scene, Real);

	// Ce qui a le droit d'etre nomme ou compte.
	TSet<FString> Names;
	TSet<int32> Numbers;
	auto AddName = [&Names](const FTalkName& N)
	{
		if (N.Id == 0) { return; }
		TArray<FTalkPromptToken> Parts;
		TalkPromptTokens(TalkText::FullName(N), Parts);
		for (const FTalkPromptToken& P : Parts) { Names.Add(P.Text.ToLower()); }
	};
	for (const FTalkPerson& P : S.Who) { AddName(P.Name); Numbers.Add(P.Age); }
	for (const FTalkFact& F : S.Facts) { AddName(F.Subject); AddName(F.Object); AddName(F.Source); Numbers.Add(F.DaysAgo); }

	static const TCHAR* Capitals[] = { TEXT("i"), TEXT("dieu"), TEXT("seigneur"), TEXT("god"), TEXT("lord"), TEXT("ciel"), TEXT("heaven") };
	static const TCHAR* Modern[] = { TEXT("téléphone"), TEXT("telephone"), TEXT("phone"), TEXT("voiture"), TEXT("internet"), TEXT("ordinateur"), TEXT("computer"), TEXT("ok"), TEXT("okay"),
		TEXT("photo"), TEXT("télévision"), TEXT("television"), TEXT("police"), TEXT("électricité"), TEXT("electricity"), TEXT("virus"), TEXT("vaccin"), TEXT("vaccine"), TEXT("covid"), TEXT("hôpital"), TEXT("hospital"),
		TEXT("robot"), TEXT("machine"), TEXT("stress"), TEXT("super"), TEXT("cool"), TEXT("guy"), TEXT("guys"), TEXT("dollar"), TEXT("dollars"), TEXT("euro"), TEXT("euros"), TEXT("json"), TEXT("joueur"), TEXT("player") };
	static const TCHAR* French[] = { TEXT("le"), TEXT("la"), TEXT("les"), TEXT("est"), TEXT("et"), TEXT("que"), TEXT("une"), TEXT("un"), TEXT("je"), TEXT("tu"), TEXT("il"), TEXT("elle"), TEXT("des"), TEXT("dans"), TEXT("pas"), TEXT("ça"), TEXT("ce"), TEXT("du"), TEXT("avec"), TEXT("pour") };
	static const TCHAR* English[] = { TEXT("the"), TEXT("is"), TEXT("and"), TEXT("that"), TEXT("you"), TEXT("it"), TEXT("he"), TEXT("she"), TEXT("they"), TEXT("of"), TEXT("to"), TEXT("in"), TEXT("was"), TEXT("not"), TEXT("with"), TEXT("for"), TEXT("this"), TEXT("have"), TEXT("has"), TEXT("so") };
	// Ce qui dit le doute. « Je l'ai vu » et « il parait » ne se valent pas : le degre ne doit pas se perdre en route.
	static const TCHAR* Doubt[] = { TEXT("dit"), TEXT("dite"), TEXT("dis"), TEXT("disent"), TEXT("raconte"), TEXT("racontent"), TEXT("raconté"), TEXT("paraît"), TEXT("parait"), TEXT("semble"), TEXT("semblerait"), TEXT("entendu"), TEXT("rumeur"), TEXT("bruit"), TEXT("appris"), TEXT("aurait"), TEXT("serait"), TEXT("auraient"), TEXT("seraient"),
		TEXT("told"), TEXT("say"), TEXT("says"), TEXT("said"), TEXT("hear"), TEXT("heard"), TEXT("seems"), TEXT("rumour"), TEXT("rumor"), TEXT("word"), TEXT("tell"), TEXT("supposedly"), TEXT("apparently") };
	int32 NumFrench = 0, NumEnglish = 0;
	// Une replique ratee n'emporte pas les autres : elle garde sa phrase simple (texte vide ici), les bonnes restent.
	FString First;
	int32 Kept = 0;
	auto CheckLine = [&](int32 i, FString& Text) -> FString
	{
		Text.TrimStartAndEndInline();
		if (Text.Len() < 2 || Text.Len() > TalkPromptRoom(S, i, Language)) { return FString::Printf(TEXT("replique %d : %d caracteres"), i + 1, Text.Len()); }
		const TCHAR End = Text[Text.Len() - 1];
		if (End != TEXT('.') && End != TEXT('!') && End != TEXT('?') && End != 0x2026)
		{
			// Il a oublie le point, ou il a ete coupe au milieu d'une phrase parce que la place manquait ?
			if (!FChar::IsAlnum(End) || Text.Len() >= TalkPromptRoom(S, i, Language) - 2) { return FString::Printf(TEXT("replique %d : phrase coupee"), i + 1); }
			Text.AppendChar(TEXT('.'));
		}
		for (const TCHAR C : Text)
		{
			// Ni balise, ni adresse, ni symbole, ni autre alphabet. U+0180 : la fin des lettres latines de nos deux langues.
			const bool bPunctuation = C >= 0x2010 && C <= 0x2026;
			if (C < 0x20 || C == 0x7F || (C >= 0x180 && !bPunctuation && C != 0x202F) || FCString::Strchr(TEXT("<>{}[]|\\/@#*`=~^$%"), C)) { return FString::Printf(TEXT("replique %d : caractere interdit U+%04X"), i + 1, (uint32)C); }
		}
		if (Text.Contains(TEXT("http")) || Text.Contains(TEXT("www."))) { return FString(TEXT("adresse")); }

		TArray<FTalkPromptToken> Tokens;
		TalkPromptTokens(Text, Tokens);
		bool bDoubt = false;
		for (int32 t = 0; t < Tokens.Num(); ++t)
		{
			const FString& Word = Tokens[t].Text;
			const FString Lower = Word.ToLower();
			if (Names.Contains(Lower)) { continue; }
			if (TalkPromptLegend(Lower)) { return FString::Printf(TEXT("nom de legende absent de la demande : %s"), *Word); }
			if (Lower.StartsWith(TEXT("joueur_"))) { return FString::Printf(TEXT("joueur inconnu : %s"), *Word); }
			const bool bCapital = FChar::IsUpper(Word[0]);
			const bool bKnown = IsKnownName(Word);
			if (bCapital && (bKnown || (!Tokens[t].bStart && !TalkPromptIn(Lower, Capitals)))) { return FString::Printf(TEXT("nom invente : %s"), *Word); }
			const int32 Number = TalkPromptNumber(Lower);
			if (Number != INDEX_NONE && !Numbers.Contains(Number))
			{
				// « tous les deux », « nous deux », « the two of us » ne comptent rien.
				const FString Before = t > 0 ? Tokens[t - 1].Text.ToLower() : FString();
				static const TCHAR* Pair[] = { TEXT("les"), TEXT("nous"), TEXT("vous"), TEXT("eux"), TEXT("the"), TEXT("us"), TEXT("those"), TEXT("ces") };
				if (Number != 2 || !TalkPromptIn(Before, Pair)) { return FString::Printf(TEXT("nombre invente : %s"), *Word); }
			}
			if (TalkPromptIn(Lower, Modern)) { return FString::Printf(TEXT("mot moderne : %s"), *Word); }
			bDoubt |= TalkPromptIn(Lower, Doubt);
			NumFrench += TalkPromptIn(Lower, French) ? 1 : 0;
			NumEnglish += TalkPromptIn(Lower, English) ? 1 : 0;
		}
		// Une nouvelle doit rester la meme nouvelle : de qui l'on parle, et a quel point on en est sur.
		const FTalkLine& Line = S.Lines[i];
		if (Line.Topic == ETalkTopic::Fact && S.Facts.IsValidIndex(Line.Fact) && !S.Facts[Line.Fact].bDenied)
		{
			const FTalkFact& F = S.Facts[Line.Fact];
			for (const FTalkName* N : { &F.Subject, &F.Object })
			{
				if (N->Id == 0 || N->Id == S.Who[0].Name.Id || N->Id == S.Who[1].Name.Id) { continue; }
				TArray<FTalkPromptToken> Parts;
				TalkPromptTokens(FullName(*N), Parts);
				// Seulement ceux que la phrase simple nomme : « il s'est enfui en laissant les siens » ne dit pas quel enfant.
				if (!SimpleLine(S, i, Language).Contains(FirstName(*N))) { continue; }
				bool bNamed = false;
				for (const FTalkPromptToken& P : Parts) { bNamed |= Tokens.ContainsByPredicate([&P](const FTalkPromptToken& X) { return X.Text.Equals(P.Text, ESearchCase::IgnoreCase); }); }
				if (!bNamed) { return FString::Printf(TEXT("replique %d : %s n'est plus nomme"), i + 1, *FullName(*N)); }
			}
			if (F.Degree > 0 && F.Subject.Id != S.Who[F.Speaker].Name.Id && !bDoubt) { return FString::Printf(TEXT("replique %d : le doute a disparu"), i + 1); }
		}
		return FString();
	};
	for (int32 i = 0; i < Rows->Num(); ++i)
	{
		const TSharedPtr<FJsonObject>* Row = nullptr;
		int32 Who = -1;
		FString Text;
		if (!(*Rows)[i].IsValid() || !(*Rows)[i]->TryGetObject(Row) || !(*Row)->TryGetNumberField(TEXT("qui"), Who) || !(*Row)->TryGetStringField(TEXT("texte"), Text)) { return Fail(TEXT("ligne mal formee")); }
		if (Who != Scene.Lines[i].Who) { return Fail(FString::Printf(TEXT("replique %d : mauvais personnage"), i + 1)); }
		const FString LineWhy = CheckLine(i, Text);
		if (!LineWhy.IsEmpty()) { if (First.IsEmpty()) { First = LineWhy; } Text.Reset(); }
		Kept += Text.IsEmpty() ? 0 : 1;
		OutLines.Add(MoveTemp(Text));
	}
	if (Language == ETalkLanguage::French ? NumEnglish > NumFrench : NumFrench > NumEnglish) { return Fail(TEXT("mauvaise langue")); }

	// Les vrais noms de joueurs reviennent a la toute fin, apres tous les controles. Du plus grand numero au plus petit : JOUEUR_1 est le debut de JOUEUR_10.
	for (FString& Line : OutLines) { for (int32 p = Real.Num() - 1; p >= 0; --p) { Line.ReplaceInline(*FString::Printf(TEXT("JOUEUR_%d"), p + 1), *Real[p], ESearchCase::IgnoreCase); } }
	if (Kept == 0) { return Fail(First); }
	OutWhy = First;
	return First.IsEmpty();
}
