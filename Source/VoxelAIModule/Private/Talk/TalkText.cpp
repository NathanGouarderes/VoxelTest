#include "Talk/TalkScene.h"
#include "Sim/SimNames.h"
#include "Internationalization/Text.h"
#include "Internationalization/TextFormatter.h"
#include "Sim/SimTalk.h"
#include "Sim/SimEmotion.h"

// =====================================================================
//  PNJ, phase 8D : les phrases simples, dans les deux langues.
//
//  Une phrase entiere par cas, jamais des morceaux colles : « que Alis » ou « de Alis » seraient faux en francais. Les tournures
//  sont choisies pour que {O} puisse etre un nom, « toi » ou « moi ». Les accords passent par |gender(masculin,feminin).
//
//  {S} celui dont on parle, {O} l'autre personne, {D} la maladie, {N} celui a qui l'on parle ; {G} {H} {M} : le genre de S, de O,
//  de celui qui parle.
// =====================================================================
namespace
{
	// Noms prefixes "TalkText" : uniques dans le build unity.
	struct FTalkPhrase { const TCHAR* Fr = nullptr; const TCHAR* En = nullptr; };
	struct FTalkFactText { FTalkPhrase Seen, Told, Rumour, Self, You; };

	const FTalkFactText& TalkTextFact(EFactType Type)
	{
		static const FTalkFactText None;
		static TMap<uint8, FTalkFactText> Table;
		if (Table.Num() == 0)
		{
			auto Add = [](EFactType T, const FTalkFactText& X) { Table.Add((uint8)T, X); };
			Add(EFactType::Helped, {
				{ TEXT("{S} est {G}|gender(venu,venue) aider chez {O}, je l'ai vu de mes yeux."), TEXT("{S} gave {O} a hand, I saw it myself.") },
				{ TEXT("{S} est {G}|gender(venu,venue) aider chez {O}, on me l'a dit."), TEXT("{S} gave {O} a hand, or so I was told.") },
				{ TEXT("{S} serait {G}|gender(venu,venue) aider chez {O}, à ce qu'il paraît."), TEXT("They say {S} gave {O} a hand.") },
				{ TEXT("Je suis {M}|gender(allé,allée) aider chez {O}."), TEXT("I gave {O} a hand.") },
				{ TEXT("On dit que tu es {G}|gender(allé,allée) aider chez {O}. C'est bien."), TEXT("I hear you gave {O} a hand. That was kind.") } });
			Add(EFactType::RefusedHelp, {
				{ TEXT("{S} n'a pas voulu aider chez {O}, je l'ai bien vu."), TEXT("{S} would not give {O} a hand, I saw it myself.") },
				{ TEXT("{S} n'a pas voulu aider chez {O}, on me l'a dit."), TEXT("{S} would not give {O} a hand, or so I was told.") },
				{ TEXT("{S} n'aurait pas voulu aider chez {O}, à ce qu'il paraît."), TEXT("They say {S} would not give {O} a hand.") },
				{ TEXT("Je n'ai pas voulu aider chez {O}, et ça me pèse."), TEXT("I would not give {O} a hand, and it weighs on me.") },
				{ TEXT("Tu n'as pas voulu aider chez {O}. Je ne l'oublie pas."), TEXT("You would not give {O} a hand. I do not forget it.") } });
			Add(EFactType::AteSeeds, {
				{ TEXT("Chez {S}, on a mangé le grain des semailles, je l'ai vu."), TEXT("{S} ate the seed corn, I saw it myself.") },
				{ TEXT("Chez {S}, on a mangé le grain des semailles, on me l'a dit."), TEXT("{S} ate the seed corn, or so I was told.") },
				{ TEXT("Chez {S}, on aurait mangé le grain des semailles, à ce qu'il paraît."), TEXT("They say {S} ate the seed corn.") },
				{ TEXT("Chez moi, on a dû manger le grain des semailles."), TEXT("We had to eat our seed corn.") },
				{ TEXT("Chez toi, on a mangé le grain des semailles, à ce qu'on dit."), TEXT("They say you ate your seed corn.") } });
			Add(EFactType::FledFamily, {
				{ TEXT("{S} s'est {G}|gender(enfui,enfuie) en laissant les siens, je l'ai vu."), TEXT("{S} ran and left the family behind, I saw it myself.") },
				{ TEXT("{S} s'est {G}|gender(enfui,enfuie) en laissant les siens, on me l'a dit."), TEXT("{S} ran and left the family behind, or so I was told.") },
				{ TEXT("{S} se serait {G}|gender(enfui,enfuie) en laissant les siens, à ce qu'il paraît."), TEXT("They say {S} ran and left the family behind.") },
				{ TEXT("Je me suis {M}|gender(enfui,enfuie) en laissant les miens. J'en ai honte."), TEXT("I ran and left my family behind. I am ashamed of it.") },
				{ TEXT("Tu t'es {G}|gender(enfui,enfuie) en laissant les tiens."), TEXT("You ran and left your family behind.") } });
			Add(EFactType::TookLand, {
				{ TEXT("{S} a eu la terre, et pas {O}. J'y étais."), TEXT("{S} got the land, and not {O}. I was there.") },
				{ TEXT("{S} a eu la terre, et pas {O}, on me l'a dit."), TEXT("{S} got the land, and not {O}, or so I was told.") },
				{ TEXT("{S} aurait eu la terre, et pas {O}, à ce qu'il paraît."), TEXT("They say {S} got the land, and not {O}.") },
				{ TEXT("J'ai eu la terre, et pas {O}."), TEXT("I got the land, and not {O}.") },
				{ TEXT("Tu as eu la terre, et pas {O}."), TEXT("You got the land, and not {O}.") } });
			Add(EFactType::HeirQuarrel, {
				{ TEXT("{S} s'est {G}|gender(fâché,fâchée) avec {O} pour l'héritage, j'y étais."), TEXT("{S} fell out with {O} over the inheritance, I was there.") },
				{ TEXT("{S} s'est {G}|gender(fâché,fâchée) avec {O} pour l'héritage, on me l'a dit."), TEXT("{S} fell out with {O} over the inheritance, or so I was told.") },
				{ TEXT("{S} se serait {G}|gender(fâché,fâchée) avec {O} pour l'héritage, à ce qu'il paraît."), TEXT("They say {S} fell out with {O} over the inheritance.") },
				{ TEXT("Je me suis {M}|gender(fâché,fâchée) avec {O} pour l'héritage."), TEXT("I fell out with {O} over the inheritance.") },
				{ TEXT("Tu t'es {G}|gender(fâché,fâchée) avec {O} pour l'héritage."), TEXT("You fell out with {O} over the inheritance.") } });
			Add(EFactType::DefiedFamily, {
				{ TEXT("{S} s'est {G}|gender(marié,mariée) contre l'avis des siens, je le sais bien."), TEXT("{S} married against the family's wishes, I saw it myself.") },
				{ TEXT("{S} s'est {G}|gender(marié,mariée) contre l'avis des siens, on me l'a dit."), TEXT("{S} married against the family's wishes, or so I was told.") },
				{ TEXT("{S} se serait {G}|gender(marié,mariée) contre l'avis des siens, à ce qu'il paraît."), TEXT("They say {S} married against the family's wishes.") },
				{ TEXT("Je me suis {M}|gender(marié,mariée) contre l'avis des miens."), TEXT("I married against my family's wishes.") },
				{ TEXT("Tu t'es {G}|gender(marié,mariée) contre l'avis des tiens."), TEXT("You married against your family's wishes.") } });
			Add(EFactType::Affair, {
				{ TEXT("{S} et {O} se voient en cachette. Je les ai vus."), TEXT("{S} and {O} meet in secret. I saw them.") },
				{ TEXT("{S} et {O} se voient en cachette, on me l'a dit."), TEXT("{S} and {O} meet in secret, or so I was told.") },
				{ TEXT("{S} et {O} se verraient en cachette, à ce qu'il paraît."), TEXT("They say {S} and {O} meet in secret.") },
				{ TEXT("Je vois {O} en cachette. Garde ça pour toi."), TEXT("I have been meeting {O} in secret. Keep it to yourself.") },
				{ TEXT("On raconte que tu vois {O} en cachette."), TEXT("They say you have been meeting {O} in secret.") } });
			Add(EFactType::UnrecognisedCouple, {
				{ TEXT("{S} et {O} vivent comme mari et femme, sans mariage. Je le sais bien."), TEXT("{S} and {O} live as a couple, unwed. I saw it myself.") },
				{ TEXT("{S} et {O} vivent comme mari et femme, sans mariage, on me l'a dit."), TEXT("{S} and {O} live as a couple, unwed, or so I was told.") },
				{ TEXT("{S} et {O} vivraient comme mari et femme, sans mariage, à ce qu'il paraît."), TEXT("They say {S} and {O} live as a couple, unwed.") },
				{ TEXT("Je vis avec {O}, et personne ne veut nous marier."), TEXT("I live with {O}, and nobody will marry us.") },
				{ TEXT("On raconte que tu vis avec {O}, sans mariage."), TEXT("They say you live with {O}, unwed.") } });
			Add(EFactType::UnrecognisedChild, {
				{ TEXT("{S} a un enfant que personne ne veut reconnaître, je le sais bien."), TEXT("{S} has a child nobody will own to, I know it well.") },
				{ TEXT("{S} a un enfant que personne ne veut reconnaître, on me l'a dit."), TEXT("{S} has a child nobody will own to, or so I was told.") },
				{ TEXT("{S} aurait un enfant que personne ne veut reconnaître, à ce qu'il paraît."), TEXT("They say {S} has a child nobody will own to.") },
				{ TEXT("J'ai un enfant que personne ne veut reconnaître."), TEXT("I have a child nobody will own to.") },
				{ TEXT("On raconte que tu as un enfant que personne ne veut reconnaître."), TEXT("They say you have a child nobody will own to.") } });
			Add(EFactType::Lied, {
				{ TEXT("{S} raconte des mensonges. J'en ai la preuve."), TEXT("{S} tells lies. I caught it myself.") },
				{ TEXT("{S} raconte des mensonges, on me l'a dit."), TEXT("{S} tells lies, or so I was told.") },
				{ TEXT("{S} raconterait des mensonges, à ce qu'il paraît."), TEXT("They say {S} tells lies.") },
				{ TEXT("Je n'ai pas dit la vérité, l'autre jour."), TEXT("I did not tell the truth, the other day.") },
				{ TEXT("Tu ne m'as pas dit la vérité."), TEXT("You did not tell me the truth.") } });
			Add(EFactType::Sick, {
				{ TEXT("{S} est malade : {D}. Je l'ai vu de mes yeux."), TEXT("{S} is down with {D}. I saw it myself.") },
				{ TEXT("{S} est malade : {D}. On me l'a dit."), TEXT("{S} is down with {D}, or so I was told.") },
				{ TEXT("{S} serait malade : {D}, à ce qu'il paraît."), TEXT("They say {S} is down with {D}.") },
				{ TEXT("Je suis malade : {D}. Ne reste pas trop près."), TEXT("I am down with {D}. Do not stand too close.") },
				{ TEXT("Tu es malade, ça se voit : {D}. Va te reposer."), TEXT("You are ill, anyone can see it: {D}. Go and rest.") } });
			Add(EFactType::BroughtSickness, {
				{ TEXT("C'est {S} qui a apporté {D} au village, j'en suis {M}|gender(certain,certaine)."), TEXT("{S} brought {D} to the village, I am sure of it.") },
				{ TEXT("C'est {S} qui a apporté {D} au village, on me l'a dit."), TEXT("{S} brought {D} to the village, or so I was told.") },
				{ TEXT("{S} aurait apporté {D} au village, à ce qu'il paraît."), TEXT("They say {S} brought {D} to the village.") },
				{ TEXT("J'ai peur d'avoir apporté {D} au village."), TEXT("I fear I brought {D} to the village.") },
				{ TEXT("On raconte que tu as apporté {D} au village."), TEXT("They say you brought {D} to the village.") } });
			Add(EFactType::Birth, {
				{ TEXT("Il y a une naissance chez {O} : {S}. J'ai vu le petit visage."), TEXT("There is a newborn in the house of {O}: {S}. I saw the little face.") },
				{ TEXT("Il y a une naissance chez {O} : {S}. On me l'a dit."), TEXT("There is a newborn in the house of {O}: {S}, or so I was told.") },
				{ TEXT("Il y aurait une naissance chez {O} : {S}, à ce qu'il paraît."), TEXT("They say there is a newborn in the house of {O}: {S}.") },
				{ TEXT("Il y a une naissance chez moi : {S}."), TEXT("There is a newborn at my house: {S}.") },
				{ TEXT("Alors, il y a une naissance chez toi : {S}. Quelle joie !"), TEXT("So, there is a newborn at your house: {S}. What joy!") } });
			Add(EFactType::Marriage, {
				{ TEXT("{S} et {O} se sont mariés, j'y étais."), TEXT("{S} and {O} got married, I was there.") },
				{ TEXT("{S} et {O} se sont mariés, on me l'a dit."), TEXT("{S} and {O} got married, or so I was told.") },
				{ TEXT("{S} et {O} se seraient mariés, à ce qu'il paraît."), TEXT("They say {S} and {O} got married.") },
				{ TEXT("Je me suis {M}|gender(marié,mariée) avec {O}."), TEXT("I got married to {O}.") },
				{ TEXT("Alors, tu as épousé {O} ! Beaucoup de bonheur à vous."), TEXT("So, you married {O}! Much happiness to you.") } });
			Add(EFactType::Death, {
				{ TEXT("{S} est {G}|gender(mort,morte). J'y étais."), TEXT("{S} is dead. I was there.") },
				{ TEXT("{S} est {G}|gender(mort,morte), on me l'a dit."), TEXT("{S} is dead, or so I was told.") },
				{ TEXT("{S} serait {G}|gender(mort,morte), à ce qu'il paraît."), TEXT("They say {S} is dead.") }, {}, {} });
			Add(EFactType::DugHole, {
				{ TEXT("{S} a creusé un grand trou près d'ici, je l'ai vu faire."), TEXT("{S} dug a great hole near here, I saw it done.") },
				{ TEXT("{S} a creusé un grand trou près d'ici, on me l'a dit."), TEXT("{S} dug a great hole near here, or so I was told.") },
				{ TEXT("{S} aurait creusé un grand trou près d'ici, à ce qu'il paraît."), TEXT("They say {S} dug a great hole near here.") },
				{ TEXT("J'ai creusé un grand trou près d'ici."), TEXT("I dug a great hole near here.") },
				{ TEXT("C'est toi qui as creusé ce grand trou."), TEXT("You are the one who dug that great hole.") } });
			Add(EFactType::HelpedVillage, {
				{ TEXT("{S} a aidé tout le village, je l'ai vu."), TEXT("{S} helped the whole village, I saw it myself.") },
				{ TEXT("{S} a aidé tout le village, on me l'a dit."), TEXT("{S} helped the whole village, or so I was told.") },
				{ TEXT("{S} aurait aidé tout le village, à ce qu'il paraît."), TEXT("They say {S} helped the whole village.") },
				{ TEXT("J'ai aidé tout le village."), TEXT("I helped the whole village.") },
				{ TEXT("Tu as aidé tout le village. Merci à toi."), TEXT("You helped the whole village. Our thanks.") } });
			Add(EFactType::Killed, {
				{ TEXT("{S} a tué {O}. Je l'ai vu de mes yeux."), TEXT("{S} killed {O}. I saw it myself.") },
				{ TEXT("{S} a tué {O}, on me l'a dit."), TEXT("{S} killed {O}, or so I was told.") },
				{ TEXT("{S} aurait tué {O}, à ce qu'il paraît."), TEXT("They say {S} killed {O}.") },
				{ TEXT("J'ai tué {O}. Je ne me le pardonne pas."), TEXT("I killed {O}. I cannot forgive myself.") },
				{ TEXT("On raconte que tu as tué {O}."), TEXT("They say you killed {O}.") } });
			Add(EFactType::Stole, {
				{ TEXT("{S} a volé chez {O}, je l'ai vu de mes yeux."), TEXT("{S} stole from {O}, I saw it myself.") },
				{ TEXT("{S} a volé chez {O}, on me l'a dit."), TEXT("{S} stole from {O}, or so I was told.") },
				{ TEXT("{S} aurait volé chez {O}, à ce qu'il paraît."), TEXT("They say {S} stole from {O}.") },
				{ TEXT("J'ai volé chez {O}, et j'en ai honte."), TEXT("I stole from {O}, and I am ashamed of it.") },
				{ TEXT("On raconte que tu as volé chez {O}."), TEXT("They say you stole from {O}.") } });
			Add(EFactType::Threatened, {
				{ TEXT("{S} a menacé {O}, je l'ai vu de mes yeux."), TEXT("{S} threatened {O}, I saw it myself.") },
				{ TEXT("{S} a menacé {O}, on me l'a dit."), TEXT("{S} threatened {O}, or so I was told.") },
				{ TEXT("{S} aurait menacé {O}, à ce qu'il paraît."), TEXT("They say {S} threatened {O}.") },
				{ TEXT("J'ai menacé {O}."), TEXT("I threatened {O}.") },
				{ TEXT("On raconte que tu as menacé {O}."), TEXT("They say you threatened {O}.") } });
			Add(EFactType::Sabotaged, {
				{ TEXT("{S} a saccagé les biens de {O}, je l'ai vu de mes yeux."), TEXT("{S} wrecked the goods of {O}, I saw it myself.") },
				{ TEXT("{S} a saccagé les biens de {O}, on me l'a dit."), TEXT("{S} wrecked the goods of {O}, or so I was told.") },
				{ TEXT("{S} aurait saccagé les biens de {O}, à ce qu'il paraît."), TEXT("They say {S} wrecked the goods of {O}.") },
				{ TEXT("J'ai saccagé les biens de {O}."), TEXT("I wrecked the goods of {O}.") },
				{ TEXT("On raconte que tu as saccagé les biens de {O}."), TEXT("They say you wrecked the goods of {O}.") } });
			Add(EFactType::Struck, {
				{ TEXT("{S} a frappé {O}, je l'ai vu de mes yeux."), TEXT("{S} struck {O}, I saw it myself.") },
				{ TEXT("{S} a frappé {O}, on me l'a dit."), TEXT("{S} struck {O}, or so I was told.") },
				{ TEXT("{S} aurait frappé {O}, à ce qu'il paraît."), TEXT("They say {S} struck {O}.") },
				{ TEXT("J'ai frappé {O}."), TEXT("I struck {O}.") },
				{ TEXT("On raconte que tu as frappé {O}."), TEXT("They say you struck {O}.") } });
			Add(EFactType::SetFire, {
				{ TEXT("{S} a mis le feu chez {O}, je l'ai vu de mes yeux."), TEXT("{S} set fire to the house of {O}, I saw it myself.") },
				{ TEXT("{S} a mis le feu chez {O}, on me l'a dit."), TEXT("{S} set fire to the house of {O}, or so I was told.") },
				{ TEXT("{S} aurait mis le feu chez {O}, à ce qu'il paraît."), TEXT("They say {S} set fire to the house of {O}.") },
				{ TEXT("J'ai mis le feu chez {O}. Je ne me le pardonne pas."), TEXT("I set fire to the house of {O}. I cannot forgive myself.") },
				{ TEXT("On raconte que tu as mis le feu chez {O}."), TEXT("They say you set fire to the house of {O}.") } });
			Add(EFactType::FalseWitness, {
				{ TEXT("{S} a accusé {O} à tort, je l'ai vu de mes yeux."), TEXT("{S} accused {O} falsely, I saw it myself.") },
				{ TEXT("{S} a accusé {O} à tort, on me l'a dit."), TEXT("{S} accused {O} falsely, or so I was told.") },
				{ TEXT("{S} aurait accusé {O} à tort, à ce qu'il paraît."), TEXT("They say {S} accused {O} falsely.") },
				{ TEXT("J'ai accusé {O} à tort."), TEXT("I accused {O} falsely.") },
				{ TEXT("On raconte que tu as accusé {O} à tort."), TEXT("They say you accused {O} falsely.") } });
			Add(EFactType::PaidJudge, {
				{ TEXT("{S} a payé {O} pour être jugé avec douceur, je l'ai vu de mes yeux."), TEXT("{S} paid {O} for a kind judgement, I saw it myself.") },
				{ TEXT("{S} a payé {O} pour être jugé avec douceur, on me l'a dit."), TEXT("{S} paid {O} for a kind judgement, or so I was told.") },
				{ TEXT("{S} aurait payé {O} pour être jugé avec douceur, à ce qu'il paraît."), TEXT("They say {S} paid {O} for a kind judgement.") },
				{ TEXT("J'ai payé {O} pour ce jugement."), TEXT("I paid {O} for that judgement.") },
				{ TEXT("On raconte que tu as payé {O} pour ce jugement."), TEXT("They say you paid {O} for that judgement.") } });
			Add(EFactType::JudgedGuilty, {
				{ TEXT("{S} a reçu un jugement : coupable, je l'ai vu de mes yeux."), TEXT("{S} was judged guilty, I saw it myself.") },
				{ TEXT("{S} a reçu un jugement : coupable, on me l'a dit."), TEXT("{S} was judged guilty, or so I was told.") },
				{ TEXT("{S} aurait reçu un jugement : coupable, à ce qu'il paraît."), TEXT("They say {S} was judged guilty.") },
				{ TEXT("On m'a jugé, et le mot était : coupable."), TEXT("I was judged guilty.") },
				{ TEXT("On t'a jugé, et le mot était : coupable."), TEXT("You were judged guilty.") } });
			Add(EFactType::Outlaw, {
				{ TEXT("{S} vit hors la loi, je l'ai vu de mes yeux."), TEXT("{S} lives outside the law, I saw it myself.") },
				{ TEXT("{S} vit hors la loi, on me l'a dit."), TEXT("{S} lives outside the law, or so I was told.") },
				{ TEXT("{S} vivrait hors la loi, à ce qu'il paraît."), TEXT("They say {S} lives outside the law.") },
				{ TEXT("Je vis hors la loi."), TEXT("I live outside the law.") },
				{ TEXT("Tu vis hors la loi. Ne reste pas ici."), TEXT("You live outside the law. Do not stay here.") } });
			Add(EFactType::HelpsOutlaw, {
				{ TEXT("{S} donne asile à {O}, je l'ai vu de mes yeux."), TEXT("{S} gives shelter to {O}, I saw it myself.") },
				{ TEXT("{S} donne asile à {O}, on me l'a dit."), TEXT("{S} gives shelter to {O}, or so I was told.") },
				{ TEXT("{S} donnerait asile à {O}, à ce qu'il paraît."), TEXT("They say {S} gives shelter to {O}.") },
				{ TEXT("Je donne asile à {O}."), TEXT("I give shelter to {O}.") },
				{ TEXT("On raconte que tu donnes asile à {O}."), TEXT("They say you give shelter to {O}.") } });
			Add(EFactType::Owes, {
				{ TEXT("{S} doit de l'argent à {O}, je l'ai vu de mes yeux."), TEXT("{S} owes money to {O}, I saw it myself.") },
				{ TEXT("{S} doit de l'argent à {O}, on me l'a dit."), TEXT("{S} owes money to {O}, or so I was told.") },
				{ TEXT("{S} devrait de l'argent à {O}, à ce qu'il paraît."), TEXT("They say {S} owes money to {O}.") },
				{ TEXT("Je dois de l'argent à {O}."), TEXT("I owe money to {O}.") },
				{ TEXT("Tu dois de l'argent à {O}."), TEXT("You owe money to {O}.") } });
			Add(EFactType::DoesNotPay, {
				{ TEXT("{S} ne paie pas ce qui est dû à {O}, je l'ai vu de mes yeux."), TEXT("{S} does not pay what is owed to {O}, I saw it myself.") },
				{ TEXT("{S} ne paie pas ce qui est dû à {O}, on me l'a dit."), TEXT("{S} does not pay what is owed to {O}, or so I was told.") },
				{ TEXT("{S} ne paierait pas ce qui est dû à {O}, à ce qu'il paraît."), TEXT("They say {S} does not pay what is owed to {O}.") },
				{ TEXT("Je n'ai pas pu payer {O}."), TEXT("I could not pay {O}.") },
				{ TEXT("On raconte que tu ne paies pas {O}."), TEXT("They say you do not pay {O}.") } });
			Add(EFactType::Usury, {
				{ TEXT("{S} a prêté à {O} avec usure, je l'ai vu de mes yeux."), TEXT("{S} lent to {O} at usury, I saw it myself.") },
				{ TEXT("{S} a prêté à {O} avec usure, on me l'a dit."), TEXT("{S} lent to {O} at usury, or so I was told.") },
				{ TEXT("{S} aurait prêté à {O} avec usure, à ce qu'il paraît."), TEXT("They say {S} lent to {O} at usury.") },
				{ TEXT("J'ai prêté à {O}, et j'ai repris davantage."), TEXT("I lent to {O}, and took back more.") },
				{ TEXT("On raconte que tu as prêté à {O} avec usure."), TEXT("They say you lent to {O} at usury.") } });
			Add(EFactType::Cheated, {
				{ TEXT("{S} a trompé {O} sur la marchandise, je l'ai vu de mes yeux."), TEXT("{S} cheated {O} on the goods, I saw it myself.") },
				{ TEXT("{S} a trompé {O} sur la marchandise, on me l'a dit."), TEXT("{S} cheated {O} on the goods, or so I was told.") },
				{ TEXT("{S} aurait trompé {O} sur la marchandise, à ce qu'il paraît."), TEXT("They say {S} cheated {O} on the goods.") },
				{ TEXT("J'ai trompé {O} sur la marchandise."), TEXT("I cheated {O} on the goods.") },
				{ TEXT("On raconte que tu as trompé {O} sur la marchandise."), TEXT("They say you cheated {O} on the goods.") } });
			Add(EFactType::GoodMaker, {
				{ TEXT("Ce que fabrique {S} est solide, je l'ai vu de mes yeux."), TEXT("What {S} makes is sound, I saw it myself.") },
				{ TEXT("Ce que fabrique {S} est solide, on me l'a dit."), TEXT("What {S} makes is sound, or so I was told.") },
				{ TEXT("Ce que fabrique {S} serait solide, à ce qu'il paraît."), TEXT("They say what {S} makes is sound.") },
				{ TEXT("Ce que je fabrique est solide."), TEXT("What I make is sound.") },
				{ TEXT("Ce que tu fabriques est solide, tout le monde le dit."), TEXT("What you make is sound, everyone says so.") } });
			Add(EFactType::HoardsGrain, {
				{ TEXT("{S} garde son grain pendant que d'autres ont faim, je l'ai vu de mes yeux."), TEXT("{S} keeps back grain while others go hungry, I saw it myself.") },
				{ TEXT("{S} garde son grain pendant que d'autres ont faim, on me l'a dit."), TEXT("{S} keeps back grain while others go hungry, or so I was told.") },
				{ TEXT("{S} garderait son grain pendant que d'autres ont faim, à ce qu'il paraît."), TEXT("They say {S} keeps back grain while others go hungry.") },
				{ TEXT("Je garde mon grain. L'hiver sera long."), TEXT("I am keeping my grain. The winter will be long.") },
				{ TEXT("On raconte que tu gardes ton grain pendant que d'autres ont faim."), TEXT("They say you keep back grain while others go hungry.") } });
			Add(EFactType::DearSeller, {
				{ TEXT("{S} a vendu bien trop cher à {O}, je l'ai vu de mes yeux."), TEXT("{S} sold far too dear to {O}, I saw it myself.") },
				{ TEXT("{S} a vendu bien trop cher à {O}, on me l'a dit."), TEXT("{S} sold far too dear to {O}, or so I was told.") },
				{ TEXT("{S} aurait vendu bien trop cher à {O}, à ce qu'il paraît."), TEXT("They say {S} sold far too dear to {O}.") },
				{ TEXT("J'ai vendu cher à {O}, c'est vrai."), TEXT("I sold dear to {O}, it is true.") },
				{ TEXT("On raconte que tu as vendu bien trop cher à {O}."), TEXT("They say you sold far too dear to {O}.") } });
			Add(EFactType::LordGave, {
				{ TEXT("{S} a nourri les pauvres, je l'ai vu de mes yeux."), TEXT("{S} fed the poor, I saw it myself.") },
				{ TEXT("{S} a nourri les pauvres, on me l'a dit."), TEXT("{S} fed the poor, or so I was told.") },
				{ TEXT("{S} aurait nourri les pauvres, à ce qu'il paraît."), TEXT("They say {S} fed the poor.") },
				{ TEXT("J'ai ouvert ma grange aux pauvres."), TEXT("I opened my barn to the poor.") },
				{ TEXT("On raconte que tu as nourri les pauvres."), TEXT("They say you fed the poor.") } });
			Add(EFactType::LordRefused, {
				{ TEXT("{S} a refusé du pain aux pauvres, je l'ai vu de mes yeux."), TEXT("{S} refused bread to the poor, I saw it myself.") },
				{ TEXT("{S} a refusé du pain aux pauvres, on me l'a dit."), TEXT("{S} refused bread to the poor, or so I was told.") },
				{ TEXT("{S} aurait refusé du pain aux pauvres, à ce qu'il paraît."), TEXT("They say {S} refused bread to the poor.") },
				{ TEXT("Ma grange n'est pas sans fond. J'ai dû refuser."), TEXT("My barn is not bottomless. I had to refuse.") },
				{ TEXT("On raconte que tu as refusé du pain aux pauvres."), TEXT("They say you refused bread to the poor.") } });
			Add(EFactType::TaxCheat, {
				{ TEXT("{S} a triché sur l'impôt, je l'ai vu de mes yeux."), TEXT("{S} cheated on the tax, I saw it myself.") },
				{ TEXT("{S} a triché sur l'impôt, on me l'a dit."), TEXT("{S} cheated on the tax, or so I was told.") },
				{ TEXT("{S} aurait triché sur l'impôt, à ce qu'il paraît."), TEXT("They say {S} cheated on the tax.") },
				{ TEXT("L'impôt est trop lourd. J'ai caché une vache."), TEXT("The tax is too heavy. I hid a cow.") },
				{ TEXT("On raconte que tu as triché sur l'impôt."), TEXT("They say you cheated on the tax.") } });
			Add(EFactType::Rioted, {
				{ TEXT("{S} a mené l'émeute du grain, je l'ai vu de mes yeux."), TEXT("{S} led the grain riot, I saw it myself.") },
				{ TEXT("{S} a mené l'émeute du grain, on me l'a dit."), TEXT("{S} led the grain riot, or so I was told.") },
				{ TEXT("{S} aurait mené l'émeute du grain, à ce qu'il paraît."), TEXT("They say {S} led the grain riot.") },
				{ TEXT("Nous avions faim. Je suis passé devant."), TEXT("We were hungry. I went first.") },
				{ TEXT("On raconte que tu as mené l'émeute du grain."), TEXT("They say you led the grain riot.") } });
			Add(EFactType::BrokeTaboo, {
				{ TEXT("{S} a brisé un interdit de sa foi, je l'ai vu de mes yeux."), TEXT("{S} broke a rule of the faith, I saw it myself.") },
				{ TEXT("{S} a brisé un interdit de sa foi, on me l'a dit."), TEXT("{S} broke a rule of the faith, or so I was told.") },
				{ TEXT("{S} aurait brisé un interdit de sa foi, à ce qu'il paraît."), TEXT("They say {S} broke a rule of the faith.") },
				{ TEXT("J'ai brisé un interdit de ma foi. Je n'en suis pas fier."), TEXT("I broke a rule of my faith. I take no pride in it.") },
				{ TEXT("On raconte que tu as brisé un interdit de ta foi."), TEXT("They say you broke a rule of your faith.") } });
			Add(EFactType::Unbeliever, {
				{ TEXT("{S} ne croit plus à rien, je le tiens de sa bouche."), TEXT("{S} no longer believes in anything, I heard it from {S}.") },
				{ TEXT("{S} ne croit plus à rien, on me l'a dit."), TEXT("{S} no longer believes in anything, or so I was told.") },
				{ TEXT("{S} ne croirait plus à rien, à ce qu'il paraît."), TEXT("They say {S} no longer believes in anything.") },
				{ TEXT("Je ne crois plus. Ne le répète pas."), TEXT("I no longer believe. Keep it to yourself.") },
				{ TEXT("On raconte que tu ne crois plus à rien."), TEXT("They say you no longer believe in anything.") } });
			Add(EFactType::SawSign, {
				{ TEXT("{S} porte un vrai pouvoir, je l'ai vu de mes yeux."), TEXT("{S} holds a true power, I saw it myself.") },
				{ TEXT("{S} porte un vrai pouvoir, on me l'a dit."), TEXT("{S} holds a true power, or so I was told.") },
				{ TEXT("{S} porterait un vrai pouvoir, à ce qu'il paraît."), TEXT("They say {S} holds a true power.") },
				{ TEXT("Quelque chose est passé à travers moi. Je ne sais pas l'expliquer."), TEXT("Something went through me. I cannot explain it.") },
				{ TEXT("On raconte que tu portes un vrai pouvoir."), TEXT("They say you hold a true power.") } });
			Add(EFactType::BrokeAsylum, {
				{ TEXT("{S} a brisé l'asile du lieu sacré, je l'ai vu de mes yeux."), TEXT("{S} broke the asylum of the sacred place, I saw it myself.") },
				{ TEXT("{S} a brisé l'asile du lieu sacré, on me l'a dit."), TEXT("{S} broke the asylum of the sacred place, or so I was told.") },
				{ TEXT("{S} aurait brisé l'asile du lieu sacré, à ce qu'il paraît."), TEXT("They say {S} broke the asylum of the sacred place.") },
				{ TEXT("La loi passe avant l'asile. J'ai fait ce qu'il fallait."), TEXT("The law comes before asylum. I did what had to be done.") },
				{ TEXT("On raconte que tu as brisé l'asile du lieu sacré."), TEXT("They say you broke the asylum of the sacred place.") } });
			Add(EFactType::ChangedFaith, {
				{ TEXT("{S} a changé de foi, je l'ai vu de mes yeux."), TEXT("{S} changed faith, I saw it myself.") },
				{ TEXT("{S} a changé de foi, on me l'a dit."), TEXT("{S} changed faith, or so I was told.") },
				{ TEXT("{S} aurait changé de foi, à ce qu'il paraît."), TEXT("They say {S} changed faith.") },
				{ TEXT("J'ai changé de foi. J'ai mes raisons."), TEXT("I changed faith. I have my reasons.") },
				{ TEXT("On raconte que tu as changé de foi."), TEXT("They say you changed faith.") } });
			Add(EFactType::Heresy, {
				{ TEXT("{S} prie comme la loi le défend, je l'ai vu de mes yeux."), TEXT("{S} prays in a way the law forbids, I saw it myself.") },
				{ TEXT("{S} prie comme la loi le défend, on me l'a dit."), TEXT("{S} prays in a way the law forbids, or so I was told.") },
				{ TEXT("{S} prierait comme la loi le défend, à ce qu'il paraît."), TEXT("They say {S} prays in a way the law forbids.") },
				{ TEXT("Je prie comme priait ma mère. Où est le mal ?"), TEXT("I pray the way my mother prayed. Where is the harm?") },
				{ TEXT("On raconte que tu pries comme la loi le défend."), TEXT("They say you pray in a way the law forbids.") } });
			Add(EFactType::VotedAgainst, {
				{ TEXT("{S} a levé la main contre le seigneur, je l'ai vu de mes yeux."), TEXT("{S} raised a hand against the lord, I saw it myself.") },
				{ TEXT("{S} a levé la main contre le seigneur, on me l'a dit."), TEXT("{S} raised a hand against the lord, or so I was told.") },
				{ TEXT("{S} aurait levé la main contre le seigneur, à ce qu'il paraît."), TEXT("They say {S} raised a hand against the lord.") },
				{ TEXT("J'ai levé la main contre le seigneur, devant tout le monde."), TEXT("I raised my hand against the lord, in front of everyone.") },
				{ TEXT("On raconte que tu as levé la main contre le seigneur."), TEXT("They say you raised your hand against the lord.") } });
			Add(EFactType::JoinedGroup, {
				{ TEXT("{S} a fondé un groupe, j'y étais."), TEXT("{S} founded a group, I was there.") },
				{ TEXT("{S} a fondé un groupe, on me l'a dit."), TEXT("{S} founded a group, or so I was told.") },
				{ TEXT("{S} aurait fondé un groupe, à ce qu'il paraît."), TEXT("They say {S} founded a group.") },
				{ TEXT("Nous avons fondé un groupe. Nous nous aidons entre nous."), TEXT("We founded a group. We help one another.") },
				{ TEXT("On raconte que tu as fondé un groupe."), TEXT("They say you founded a group.") } });
			Add(EFactType::Exploit, {
				{ TEXT("Ce que {S} a fait, peu de gens l'auraient fait. J'y étais."), TEXT("What {S} did, few would have done. I was there.") },
				{ TEXT("Ce que {S} a fait, peu de gens l'auraient fait. On me l'a raconté."), TEXT("What {S} did, few would have done. I was told about it.") },
				{ TEXT("{S} aurait fait une chose que personne ne fait, à ce qu'il paraît."), TEXT("They say {S} did something nobody does.") },
				{ TEXT("On me regarde autrement, depuis ce jour-là. Je n'ai fait que ce qu'il fallait."), TEXT("People look at me differently since that day. I only did what had to be done.") },
				{ TEXT("On raconte partout ce que tu as fait."), TEXT("Everyone tells what you did.") } });
			Add(EFactType::GodsAreMen, {
				{ TEXT("{S} dit que les dieux sont des gens comme nous. Quel orgueil !"), TEXT("{S} says the gods are people like us. What pride!") },
				{ TEXT("{S} dit que les dieux sont des gens comme nous, on me l'a rapporté."), TEXT("{S} says the gods are people like us, or so I was told.") },
				{ TEXT("{S} dirait que les dieux sont des gens comme nous, à ce qu'il paraît."), TEXT("They say {S} claims the gods are people like us.") },
				{ TEXT("Ceux que l'on appelle dieux sont des gens. Puissants, mais des gens."), TEXT("Those we call gods are people. Powerful, but people.") },
				{ TEXT("Tu dis que les dieux sont des gens. Qui te croira ?"), TEXT("You say the gods are people. Who will believe you?") } });
			Add(EFactType::WonContest, {
				{ TEXT("{S} a gagné le concours de la fête, je l'ai vu de mes yeux."), TEXT("{S} won the contest at the feast, I saw it myself.") },
				{ TEXT("{S} a gagné le concours de la fête, on me l'a dit."), TEXT("{S} won the contest at the feast, or so I was told.") },
				{ TEXT("{S} aurait gagné le concours de la fête, à ce qu'il paraît."), TEXT("They say {S} won the contest at the feast.") },
				{ TEXT("J'ai gagné le concours de la fête !"), TEXT("I won the contest at the feast!") },
				{ TEXT("Tu as gagné le concours de la fête, on ne parle que de ça."), TEXT("You won the contest at the feast, everyone talks about it.") } });
			Add(EFactType::FeastedInDearth, {
				{ TEXT("{S} a festoyé pendant que nous comptions nos sacs. Je l'ai vu."), TEXT("{S} feasted while we counted our sacks. I saw it.") },
				{ TEXT("{S} a festoyé en pleine disette, on me l'a dit."), TEXT("{S} feasted in the middle of the dearth, or so I was told.") },
				{ TEXT("{S} aurait festoyé en pleine disette, à ce qu'il paraît."), TEXT("They say {S} feasted in the middle of the dearth.") },
				{ TEXT("Oui, j'ai donné une fête, même cette année-là. On ne vit pas que de prudence."), TEXT("Yes, I held a feast, even that year. One does not live on caution alone.") },
				{ TEXT("On raconte que tu as festoyé en pleine disette."), TEXT("They say you feasted in the middle of the dearth.") } });
			Add(EFactType::Emptied, {
				{ TEXT("{S} s'est effondré d'un coup, sans fièvre ni blessure. Je l'ai vu."), TEXT("{S} collapsed all at once, with no fever and no wound. I saw it.") },
				{ TEXT("{S} s'est effondré d'un coup, sans fièvre ni blessure, on me l'a dit."), TEXT("{S} collapsed all at once, with no fever and no wound, or so I was told.") },
				{ TEXT("{S} se serait effondré d'un coup, sans raison, à ce qu'il paraît."), TEXT("They say {S} collapsed all at once, for no reason.") },
				{ TEXT("Mes forces m'ont quitté d'un coup. Je ne comprends pas."), TEXT("My strength left me all at once. I do not understand.") },
				{ TEXT("On raconte que tu t'es effondré d'un coup, sans raison."), TEXT("They say you collapsed all at once, for no reason.") } });
			Add(EFactType::SaysMasterFell, {
				{ TEXT("{S} raconte qu'un grand maître du ki est tombé. Je l'ai entendu."), TEXT("{S} says a great ki master has fallen. I heard it.") },
				{ TEXT("{S} raconte qu'un grand maître du ki est tombé, à ce qu'on m'a dit."), TEXT("{S} says a great ki master has fallen, or so I was told.") },
				{ TEXT("Il paraît que {S} parle d'un grand maître du ki qui serait tombé."), TEXT("They say {S} speaks of a great ki master who has fallen.") },
				{ TEXT("Un grand maître du ki est tombé. Je n'en dors plus."), TEXT("A great ki master has fallen. I cannot sleep.") },
				{ TEXT("C'est toi qui racontes qu'un grand maître du ki est tombé ?"), TEXT("Are you the one saying a great ki master has fallen?") } });
			Add(EFactType::StrangerAtPrayer, {
				{ TEXT("{S} se tenait au fond, à la cérémonie. Je l'ai vu de mes yeux."), TEXT("{S} stood at the back during the ceremony. I saw it myself.") },
				{ TEXT("{S} est venu à la cérémonie, on me l'a dit."), TEXT("{S} came to the ceremony, or so I was told.") },
				{ TEXT("{S} serait venu à la cérémonie, à ce qu'il paraît."), TEXT("They say {S} came to the ceremony.") },
				{ TEXT("Je suis venu à la cérémonie, pour écouter."), TEXT("I came to the ceremony, to listen.") },
				{ TEXT("Tu étais à la cérémonie. On t'a remarqué."), TEXT("You were at the ceremony. People noticed you.") } });
			Add(EFactType::SavedLife, {
				{ TEXT("{S} a sorti {O} des gravats. Je l'ai vu de mes yeux."), TEXT("{S} pulled {O} out of the rubble. I saw it myself.") },
				{ TEXT("{S} a sorti {O} des gravats, on me l'a dit."), TEXT("{S} pulled {O} out of the rubble, or so I was told.") },
				{ TEXT("{S} aurait sorti {O} des gravats, à ce qu'il paraît."), TEXT("They say {S} pulled {O} out of the rubble.") },
				{ TEXT("J'ai sorti {O} des gravats. N'importe qui l'aurait fait."), TEXT("I pulled {O} out of the rubble. Anyone would have done it.") },
				{ TEXT("C'est toi qui as sorti {O} des gravats. On ne l'oubliera pas."), TEXT("You pulled {O} out of the rubble. We will not forget it.") } });
			Add(EFactType::Razed, {
				{ TEXT("C'est {S} qui a tout détruit. Je l'ai vu de mes yeux."), TEXT("{S} is the one who destroyed everything. I saw it myself.") },
				{ TEXT("C'est {S} qui a tout détruit, on me l'a dit."), TEXT("{S} is the one who destroyed everything, or so I was told.") },
				{ TEXT("Ce serait {S} qui a tout détruit, à ce qu'il paraît."), TEXT("They say {S} is the one who destroyed everything.") },
				{ TEXT("Ce qui est tombé ce jour-là, c'est moi."), TEXT("What fell that day was my doing.") },
				{ TEXT("On dit que c'est toi qui as tout détruit."), TEXT("They say you are the one who destroyed everything.") } });
			Add(EFactType::CriedWolf, {
				{ TEXT("{S} a crié au danger, et il n'y avait rien. J'ai couru pour rien."), TEXT("{S} cried danger, and there was nothing. I ran for nothing.") },
				{ TEXT("{S} a crié au danger pour rien, on me l'a dit."), TEXT("{S} cried danger over nothing, or so I was told.") },
				{ TEXT("{S} aurait crié au danger pour rien, à ce qu'il paraît."), TEXT("They say {S} cried danger over nothing.") },
				{ TEXT("J'ai crié au danger, et je me suis trompé. J'avais peur."), TEXT("I cried danger, and I was wrong. I was afraid.") },
				{ TEXT("Tu as crié au danger, et il n'y avait rien."), TEXT("You cried danger, and there was nothing.") } });
			// Seuls les membres le savent, et son importance est nulle : personne n'en parle de lui-meme. Ces phrases ne nomment rien.
			Add(EFactType::JoinedSecret, {
				{ TEXT("{S} est des nôtres. N'en parle à personne."), TEXT("{S} is one of us. Tell no one.") },
				{ TEXT("{S} serait des nôtres, on me l'a dit tout bas."), TEXT("{S} is one of us, or so I was told in a whisper.") },
				{ TEXT("{S} serait des nôtres, à ce qu'il paraît."), TEXT("They say {S} is one of us.") },
				{ TEXT("Je suis des vôtres, à présent."), TEXT("I am one of you now.") },
				{ TEXT("Tu es des nôtres, à présent."), TEXT("You are one of us now.") } });
			Add(EFactType::SeeksWork, {
				{ TEXT("{S} cherche du travail, je l'ai vu de mes yeux."), TEXT("{S} is looking for work, I saw it myself.") },
				{ TEXT("{S} cherche du travail, on me l'a dit."), TEXT("{S} is looking for work, or so I was told.") },
				{ TEXT("{S} chercherait du travail, à ce qu'il paraît."), TEXT("They say {S} is looking for work.") },
				{ TEXT("Je cherche du travail."), TEXT("I am looking for work.") },
				{ TEXT("Tu cherches du travail, je crois."), TEXT("You are looking for work, I think.") } });
			Add(EFactType::SeeksHands, {
				{ TEXT("{S} cherche des bras, je l'ai vu de mes yeux."), TEXT("{S} is looking for hands, I saw it myself.") },
				{ TEXT("{S} cherche des bras, on me l'a dit."), TEXT("{S} is looking for hands, or so I was told.") },
				{ TEXT("{S} chercherait des bras, à ce qu'il paraît."), TEXT("They say {S} is looking for hands.") },
				{ TEXT("Je cherche des bras."), TEXT("I am looking for hands.") },
				{ TEXT("Tu cherches des bras, je crois."), TEXT("You are looking for hands, I think.") } });
		}
		const FTalkFactText* Found = Table.Find((uint8)Type);
		return Found ? *Found : None;
	}

	const FTalkPhrase TalkTextGreet[] = {
		{ TEXT("Bonjour, {N}."), TEXT("Good morning, {N}.") },
		{ TEXT("Salut, {N}."), TEXT("Good day, {N}.") },
		{ TEXT("Bonsoir, {N}."), TEXT("Good evening, {N}.") },
		{ TEXT("Ah, {N} ! Ça fait plaisir de te voir."), TEXT("Ah, {N}! It is good to see you.") },
		{ TEXT("Tiens. {N}."), TEXT("Well. {N}.") } };
	const FTalkPhrase TalkTextWhen[] = {
		{ TEXT("C'était aujourd'hui."), TEXT("It was today.") },
		{ TEXT("C'était hier."), TEXT("It was yesterday.") },
		{ TEXT("C'était il y a quelques jours."), TEXT("It was a few days ago.") },
		{ TEXT("C'était il y a quelques semaines."), TEXT("It was a few weeks ago.") },
		{ TEXT("Ça remonte à des mois."), TEXT("It was months ago.") },
		{ TEXT("Ça remonte à des années."), TEXT("It was years ago.") } };
	const FTalkPhrase TalkTextGood[] = {
		{ TEXT("Tant mieux. On a besoin de gens comme ça."), TEXT("Good. We need people like that.") },
		{ TEXT("Voilà qui fait plaisir à entendre."), TEXT("That is good to hear.") } };
	const FTalkPhrase TalkTextBad[] = {
		{ TEXT("Eh bien, je n'aurais pas cru ça."), TEXT("Well, I would not have thought it.") },
		{ TEXT("Ça ne m'étonne pas."), TEXT("That does not surprise me.") },
		{ TEXT("Il va falloir faire attention."), TEXT("We had better be careful.") } };
	const FTalkPhrase TalkTextSad[] = {
		{ TEXT("Quelle misère."), TEXT("What a sorrow.") },
		{ TEXT("Que le malheur passe loin de nous."), TEXT("May misfortune pass us by.") } };
	const FTalkPhrase TalkTextNews[] = {
		{ TEXT("C'est une bonne nouvelle."), TEXT("That is good news.") },
		{ TEXT("On en parlera encore longtemps."), TEXT("They will talk about it for a long time.") } };
	const FTalkPhrase TalkTextConfess = { TEXT("Au moins, tu le dis en face."), TEXT("At least you say it to my face.") };
	const FTalkPhrase TalkTextDeny = { TEXT("Ce que l'on raconte sur moi n'est pas vrai."), TEXT("What they say about me is not true.") };
	const FTalkPhrase TalkTextDenyReact = { TEXT("Si tu le dis."), TEXT("If you say so.") };
	const FTalkPhrase TalkTextLand[] = {
		{ TEXT("La terre nous a réservé des surprises, cette année."), TEXT("The land had surprises for us this year.") },
		{ TEXT("Je n'ai pas fini de penser à la récolte."), TEXT("The harvest is still on my mind.") } };
	// Dans l'ordre d'ESimSeason.
	const FTalkPhrase TalkTextSeason[4][3] = {
		{ { TEXT("Le froid ne lâche pas."), TEXT("This cold will not let go.") }, { TEXT("Il me tarde de revoir le printemps."), TEXT("I long for the spring.") }, { TEXT("Garde ton bois au sec."), TEXT("Keep your wood dry.") } },
		{ { TEXT("Les jours rallongent, enfin."), TEXT("The days are getting longer at last.") }, { TEXT("La terre se réveille."), TEXT("The land is waking up.") }, { TEXT("Il y a de l'ouvrage, en ce moment."), TEXT("There is plenty of work just now.") } },
		{ { TEXT("Quelle chaleur."), TEXT("What heat.") }, { TEXT("Pourvu que l'orage passe à côté."), TEXT("Let us hope the storm goes by.") }, { TEXT("Les blés sont beaux, cette saison."), TEXT("The wheat looks fine this season.") } },
		{ { TEXT("Les soirées fraîchissent."), TEXT("The evenings are turning cold.") }, { TEXT("Il faut penser aux réserves."), TEXT("Time to think of our stores.") }, { TEXT("Les feuilles tombent déjà."), TEXT("The leaves are falling already.") } } };
	// Dans l'ordre d'EEmotion.
	const FTalkPhrase TalkTextMood[] = {
		{ TEXT("J'ai le cœur léger, ces temps-ci."), TEXT("My heart is light these days.") },
		{ TEXT("Je peux être {M}|gender(fier,fière) de ce que j'ai fait."), TEXT("I can be proud of what I did.") },
		{ TEXT("On m'a bien aidé, je ne l'oublie pas."), TEXT("I was helped, and I do not forget it.") },
		{ TEXT("Je pense beaucoup aux miens."), TEXT("I think of my family a great deal.") },
		{ TEXT("J'ai eu peur, mais c'est passé."), TEXT("I was afraid, but it is over.") },
		{ TEXT("Je crois que le meilleur est à venir."), TEXT("I think better days are coming.") },
		{ TEXT("Je n'ai le cœur à rien, tu sais."), TEXT("I have no heart for anything, you know.") },
		{ TEXT("Je ne dors plus tranquille."), TEXT("I do not sleep soundly any more.") },
		{ TEXT("Ne me parle pas trop, je suis en colère."), TEXT("Do not talk to me too much, I am angry.") },
		{ TEXT("J'ose à peine lever les yeux."), TEXT("I hardly dare look up.") },
		{ TEXT("Il y a une chose que je me reproche."), TEXT("There is something I blame myself for.") },
		{ TEXT("Je me sens bien {M}|gender(seul,seule)."), TEXT("I feel quite alone.") },
		{ TEXT("Certains ont plus de chance que d'autres."), TEXT("Some have more luck than others.") },
		{ TEXT("On se moque de moi, je le sens."), TEXT("I am being made a fool of, I can feel it.") },
		{ TEXT("Il y a des gens que je ne salue plus."), TEXT("There are people I no longer greet.") } };
	static_assert(UE_ARRAY_COUNT(TalkTextMood) == (int32)EEmotion::Count, "une phrase par emotion");
	const FTalkPhrase TalkTextDisease[] = {
		{ TEXT("une mauvaise fièvre"), TEXT("a bad fever") }, { TEXT("la dysenterie"), TEXT("the flux") },
		{ TEXT("la variole"), TEXT("smallpox") }, { TEXT("la peste"), TEXT("the plague") } };
	const FTalkPhrase TalkTextSickness = { TEXT("la maladie"), TEXT("the sickness") };

	struct FTalkJobText { const TCHAR* Man; const TCHAR* Woman; const TCHAR* En; };
	const FTalkJobText TalkTextJobs[] = {
		{ TEXT("villageois"), TEXT("villageoise"), TEXT("villager") }, { TEXT("paysan"), TEXT("paysanne"), TEXT("peasant") },
		{ TEXT("forgeron"), TEXT("forgeronne"), TEXT("smith") }, { TEXT("aubergiste"), TEXT("aubergiste"), TEXT("innkeeper") },
		{ TEXT("garde"), TEXT("garde"), TEXT("guard") }, { TEXT("marchand"), TEXT("marchande"), TEXT("merchant") },
		{ TEXT("mineur"), TEXT("mineuse"), TEXT("miner") }, { TEXT("bûcheron"), TEXT("bûcheronne"), TEXT("woodcutter") },
		{ TEXT("enfant"), TEXT("enfant"), TEXT("child") } };

	FString TalkTextPick(const FTalkPhrase& P, ETalkLanguage Language)
	{
		const TCHAR* Text = Language == ETalkLanguage::French ? P.Fr : P.En;
		return Text ? FString(Text) : FString();
	}

	// 100 prenoms d'hommes, 100 de femmes. Le compte est verifie par ValidateTables.
	const TCHAR* TalkTextFirst[2][100] = {
		{ TEXT("Jehan"), TEXT("Guillaume"), TEXT("Thibaut"), TEXT("Robin"), TEXT("Colin"), TEXT("Perrin"), TEXT("Gautier"), TEXT("Renaud"), TEXT("Hugues"), TEXT("Raoul"),
		  TEXT("Mathieu"), TEXT("Simon"), TEXT("Étienne"), TEXT("Gilles"), TEXT("Bertrand"), TEXT("Arnaud"), TEXT("Bastien"), TEXT("Clément"), TEXT("Denis"), TEXT("Eudes"),
		  TEXT("Foulques"), TEXT("Geoffroy"), TEXT("Gervais"), TEXT("Gontran"), TEXT("Guérin"), TEXT("Henri"), TEXT("Hervé"), TEXT("Isambard"), TEXT("Jacquet"), TEXT("Josselin"),
		  TEXT("Lambert"), TEXT("Laurent"), TEXT("Louis"), TEXT("Lucas"), TEXT("Martin"), TEXT("Michel"), TEXT("Milon"), TEXT("Nicolas"), TEXT("Odon"), TEXT("Ogier"),
		  TEXT("Olivier"), TEXT("Oudin"), TEXT("Pascal"), TEXT("Philippe"), TEXT("Pierrot"), TEXT("Quentin"), TEXT("Raimond"), TEXT("Rémi"), TEXT("Richard"), TEXT("Robert"),
		  TEXT("Roger"), TEXT("Roland"), TEXT("Samson"), TEXT("Savari"), TEXT("Séverin"), TEXT("Tancrède"), TEXT("Thierry"), TEXT("Thomas"), TEXT("Tristan"), TEXT("Urbain"),
		  TEXT("Valentin"), TEXT("Vivien"), TEXT("Yvain"), TEXT("Yves"), TEXT("Adam"), TEXT("Adémar"), TEXT("Aimeri"), TEXT("Alain"), TEXT("Albin"), TEXT("Alleaume"),
		  TEXT("Amaury"), TEXT("Ancel"), TEXT("André"), TEXT("Anselme"), TEXT("Antoine"), TEXT("Aubert"), TEXT("Aubin"), TEXT("Baudouin"), TEXT("Benoît"), TEXT("Bérenger"),
		  TEXT("Bernard"), TEXT("Brice"), TEXT("Charlot"), TEXT("Conan"), TEXT("Drogon"), TEXT("Édouard"), TEXT("Enguerrand"), TEXT("Ernaud"), TEXT("Évrard"), TEXT("Ferrand"),
		  TEXT("Florent"), TEXT("Garin"), TEXT("Gaspard"), TEXT("Gérard"), TEXT("Gerbert"), TEXT("Girard"), TEXT("Godefroy"), TEXT("Grégoire"), TEXT("Guiraud"), TEXT("Herbert") },
		{ TEXT("Alis"), TEXT("Perrine"), TEXT("Mahaut"), TEXT("Guillemette"), TEXT("Jehanne"), TEXT("Marion"), TEXT("Isabeau"), TEXT("Ermengarde"), TEXT("Adèle"), TEXT("Agnès"),
		  TEXT("Aliénor"), TEXT("Alix"), TEXT("Amélie"), TEXT("Anne"), TEXT("Aude"), TEXT("Aveline"), TEXT("Barbe"), TEXT("Béatrice"), TEXT("Berthe"), TEXT("Brunehaut"),
		  TEXT("Catherine"), TEXT("Cécile"), TEXT("Clémence"), TEXT("Colette"), TEXT("Constance"), TEXT("Denise"), TEXT("Douce"), TEXT("Édith"), TEXT("Éléonore"), TEXT("Élise"),
		  TEXT("Éloïse"), TEXT("Emma"), TEXT("Emmeline"), TEXT("Étiennette"), TEXT("Eustachie"), TEXT("Félicie"), TEXT("Flore"), TEXT("Geneviève"), TEXT("Gertrude"), TEXT("Gilette"),
		  TEXT("Gisèle"), TEXT("Godelieve"), TEXT("Guibourc"), TEXT("Havoise"), TEXT("Hélène"), TEXT("Héloïse"), TEXT("Hermine"), TEXT("Hersende"), TEXT("Hildegarde"), TEXT("Ida"),
		  TEXT("Ide"), TEXT("Jacotte"), TEXT("Jacqueline"), TEXT("Jeannette"), TEXT("Julienne"), TEXT("Laurence"), TEXT("Léonie"), TEXT("Liénarde"), TEXT("Luce"), TEXT("Lucie"),
		  TEXT("Mabile"), TEXT("Madeleine"), TEXT("Margot"), TEXT("Marguerite"), TEXT("Marie"), TEXT("Marotte"), TEXT("Marthe"), TEXT("Mathilde"), TEXT("Maude"), TEXT("Mélisande"),
		  TEXT("Michelle"), TEXT("Nicole"), TEXT("Odette"), TEXT("Odile"), TEXT("Oriane"), TEXT("Pernelle"), TEXT("Pétronille"), TEXT("Philippa"), TEXT("Radegonde"), TEXT("Raymonde"),
		  TEXT("Reine"), TEXT("Richilde"), TEXT("Rosalinde"), TEXT("Sibylle"), TEXT("Simone"), TEXT("Solange"), TEXT("Suzanne"), TEXT("Tiphaine"), TEXT("Thècle"), TEXT("Théophanie"),
		  TEXT("Thomasse"), TEXT("Ursule"), TEXT("Valentine"), TEXT("Véronique"), TEXT("Yolande"), TEXT("Yseult"), TEXT("Yvonne"), TEXT("Yvette"), TEXT("Zoé"), TEXT("Blanche") } };

	const TCHAR* TalkTextFamily[] = {
		TEXT("Lefèvre"), TEXT("Delorme"), TEXT("Vasseur"), TEXT("Garnier"), TEXT("Morel"), TEXT("Fontenay"), TEXT("Beaumont"), TEXT("Duval"), TEXT("Lenormand"), TEXT("Aubry"),
		TEXT("Barbier"), TEXT("Bellanger"), TEXT("Besnard"), TEXT("Blondel"), TEXT("Boisseau"), TEXT("Bourdin"), TEXT("Brisset"), TEXT("Brunel"), TEXT("Cardin"), TEXT("Carlier"),
		TEXT("Caron"), TEXT("Chabert"), TEXT("Chauvin"), TEXT("Chevrier"), TEXT("Colas"), TEXT("Cordier"), TEXT("Cousteau"), TEXT("Crépin"), TEXT("Dampierre"), TEXT("Daguet"),
		TEXT("Delacourt"), TEXT("Delaunay"), TEXT("Descamps"), TEXT("Desmarets"), TEXT("Doucet"), TEXT("Drouet"), TEXT("Dubois"), TEXT("Dufour"), TEXT("Dujardin"), TEXT("Dumoulin"),
		TEXT("Dupré"), TEXT("Durand"), TEXT("Escoffier"), TEXT("Fauchet"), TEXT("Faucheux"), TEXT("Fournier"), TEXT("Fromentin"), TEXT("Gaillot"), TEXT("Gaudin"), TEXT("Gillard"),
		TEXT("Godard"), TEXT("Gosselin"), TEXT("Grandin"), TEXT("Grimaud"), TEXT("Guichard"), TEXT("Guilbert"), TEXT("Hamelin"), TEXT("Hardouin"), TEXT("Hébert"), TEXT("Huguet"),
		TEXT("Jacquemin"), TEXT("Jolivet"), TEXT("Jourdain"), TEXT("Lacroix"), TEXT("Lagarde"), TEXT("Lambertin"), TEXT("Langlois"), TEXT("Lavigne"), TEXT("Leblond"), TEXT("Leclerc"),
		TEXT("Lecomte"), TEXT("Legrand"), TEXT("Lemaire"), TEXT("Lemoine"), TEXT("Lepage"), TEXT("Leroux"), TEXT("Lesage"), TEXT("Letellier"), TEXT("Levasseur"), TEXT("Loiseau"),
		TEXT("Mahieu"), TEXT("Maillard"), TEXT("Malherbe"), TEXT("Marchais"), TEXT("Masson"), TEXT("Maucourt"), TEXT("Mercier"), TEXT("Montfort"), TEXT("Moreau"), TEXT("Morin"),
		TEXT("Moulinier"), TEXT("Naudin"), TEXT("Olivet"), TEXT("Pasquier"), TEXT("Pelletier"), TEXT("Perrault"), TEXT("Picard"), TEXT("Pinson"), TEXT("Poirier"), TEXT("Poitevin"),
		TEXT("Prudhomme"), TEXT("Quesnel"), TEXT("Rabier"), TEXT("Raymondin"), TEXT("Regnault"), TEXT("Renaudin"), TEXT("Ricard"), TEXT("Rousseau"), TEXT("Sabatier"), TEXT("Saulnier"),
		TEXT("Savary"), TEXT("Tavernier"), TEXT("Tessier"), TEXT("Thibault"), TEXT("Tixier"), TEXT("Tourneur"), TEXT("Valois"), TEXT("Vannier"), TEXT("Vauquelin"), TEXT("Verdier") };

	uint32 TalkTextHash(const FTalkScene& Scene, int32 Line)
	{
		return HashCombineFast(HashCombineFast(GetTypeHash(Scene.Serial), Scene.Who[0].Name.Id), (uint32)Line * 31u + 7u);
	}

	// Quelqu'un dans la bouche de Speaker : « moi », « toi », ou son nom.
	FString TalkTextWho(const FTalkScene& Scene, const FTalkName& Name, int32 Speaker, ETalkLanguage Language)
	{
		const bool bFrench = Language == ETalkLanguage::French;
		if (Name.Id == 0) { return bFrench ? TEXT("quelqu'un") : TEXT("someone"); }
		if (Name.Id == Scene.Who[Speaker].Name.Id) { return bFrench ? TEXT("moi") : TEXT("me"); }
		if (Name.Id == Scene.Who[1 - Speaker].Name.Id) { return bFrench ? TEXT("toi") : TEXT("you"); }
		return TalkText::FullName(Name);
	}

	FString TalkTextFormat(const FString& Pattern, const FTalkScene& Scene, int32 Speaker, const FTalkFact* Fact, ETalkLanguage Language)
	{
		auto Gender = [](bool bFemale) { return FFormatArgumentValue(bFemale ? ETextGender::Feminine : ETextGender::Masculine); };
		FFormatNamedArguments A;
		A.Add(TEXT("N"), FText::FromString(TalkText::FirstName(Scene.Who[1 - Speaker].Name)));
		A.Add(TEXT("M"), Gender(Scene.Who[Speaker].Name.bFemale));
		if (Fact)
		{
			const bool bBirth = Fact->Type == (uint8)EFactType::Birth;
			A.Add(TEXT("S"), FText::FromString(bBirth ? TalkText::FirstName(Fact->Subject) : TalkTextWho(Scene, Fact->Subject, Speaker, Language)));
			A.Add(TEXT("O"), FText::FromString(TalkTextWho(Scene, Fact->Object, Speaker, Language)));
			A.Add(TEXT("G"), Gender(Fact->Subject.bFemale));
			A.Add(TEXT("H"), Gender(Fact->Object.bFemale));
			A.Add(TEXT("D"), FText::FromString(TalkTextPick(Fact->Disease < UE_ARRAY_COUNT(TalkTextDisease) ? TalkTextDisease[Fact->Disease] : TalkTextSickness, Language)));
		}
		return FText::Format(FTextFormat::FromString(Pattern), A).ToString();
	}

	int32 TalkTextWhenIndex(int32 Days) { return Days <= 0 ? 0 : Days == 1 ? 1 : Days < 8 ? 2 : Days < 45 ? 3 : Days < 365 ? 4 : 5; }

	// Phase 9 : la victime est la, elle parle ou elle ecoute. « Jehan m'a frappe », jamais « Jehan a frappe moi ».
	struct FTalkVictimText { FTalkPhrase OtherMe, OtherYou, MeYou, YouMe; };
	const FTalkVictimText* TalkTextVictim(EFactType Type)
	{
		static TMap<uint8, FTalkVictimText> Table;
		if (Table.Num() == 0)
		{
			Table.Add((uint8)EFactType::Threatened, {
				{ TEXT("{S} m'a {H}|gender(menacé,menacée)."), TEXT("{S} threatened me.") },
				{ TEXT("{S} t'a {H}|gender(menacé,menacée), à ce qu'on dit."), TEXT("They say {S} threatened you.") },
				{ TEXT("Je t'ai {H}|gender(menacé,menacée), je le sais."), TEXT("I threatened you, I know it.") },
				{ TEXT("Tu m'as {H}|gender(menacé,menacée). Je ne l'oublie pas."), TEXT("You threatened me. I do not forget it.") } });
			Table.Add((uint8)EFactType::Struck, {
				{ TEXT("{S} m'a {H}|gender(frappé,frappée)."), TEXT("{S} struck me.") },
				{ TEXT("{S} t'a {H}|gender(frappé,frappée), à ce qu'on dit."), TEXT("They say {S} struck you.") },
				{ TEXT("Je t'ai {H}|gender(frappé,frappée), je le sais."), TEXT("I struck you, I know it.") },
				{ TEXT("Tu m'as {H}|gender(frappé,frappée). Je ne l'oublie pas."), TEXT("You struck me. I do not forget it.") } });
			Table.Add((uint8)EFactType::Sabotaged, {
				{ TEXT("{S} a saccagé mes biens."), TEXT("{S} wrecked my goods.") },
				{ TEXT("{S} a saccagé tes biens, à ce qu'on dit."), TEXT("They say {S} wrecked your goods.") },
				{ TEXT("J'ai saccagé tes biens, je le sais."), TEXT("I wrecked your goods, I know it.") },
				{ TEXT("Tu as saccagé mes biens. Je ne l'oublie pas."), TEXT("You wrecked my goods. I do not forget it.") } });
			Table.Add((uint8)EFactType::SetFire, {
				{ TEXT("{S} a mis le feu à ma maison."), TEXT("{S} set fire to my house.") },
				{ TEXT("{S} a mis le feu à ta maison, à ce qu'on dit."), TEXT("They say {S} set fire to your house.") },
				{ TEXT("J'ai mis le feu à ta maison. Je ne me le pardonne pas."), TEXT("I set fire to your house. I cannot forgive myself.") },
				{ TEXT("Tu as mis le feu à ma maison. Je ne l'oublie pas."), TEXT("You set fire to my house. I do not forget it.") } });
			Table.Add((uint8)EFactType::FalseWitness, {
				{ TEXT("{S} m'a {H}|gender(accusé,accusée) à tort."), TEXT("{S} accused me falsely.") },
				{ TEXT("{S} t'a {H}|gender(accusé,accusée) à tort, à ce qu'on dit."), TEXT("They say {S} accused you falsely.") },
				{ TEXT("Je t'ai {H}|gender(accusé,accusée) à tort."), TEXT("I accused you falsely.") },
				{ TEXT("Tu m'as {H}|gender(accusé,accusée) à tort. Je ne l'oublie pas."), TEXT("You accused me falsely. I do not forget it.") } });
			Table.Add((uint8)EFactType::PaidJudge, {
				{ TEXT("{S} m'a {H}|gender(payé,payée) pour un jugement plus doux."), TEXT("{S} paid me for a kinder judgement.") },
				{ TEXT("{S} t'a {H}|gender(payé,payée) pour un jugement plus doux, à ce qu'on dit."), TEXT("They say {S} paid you for a kinder judgement.") },
				{ TEXT("Je t'ai {H}|gender(payé,payée) pour ce jugement."), TEXT("I paid you for that judgement.") },
				{ TEXT("Tu m'as {H}|gender(payé,payée) pour ce jugement."), TEXT("You paid me for that judgement.") } });
			Table.Add((uint8)EFactType::HelpsOutlaw, {
				{ TEXT("{S} me donne asile."), TEXT("{S} gives me shelter.") },
				{ TEXT("{S} te donne asile, à ce qu'on dit."), TEXT("They say {S} gives you shelter.") },
				{ TEXT("Je te donne asile, ne le dis pas."), TEXT("I give you shelter, do not say it.") },
				{ TEXT("Tu me donnes asile, merci."), TEXT("You give me shelter, thank you.") } });
			Table.Add((uint8)EFactType::Owes, {
				{ TEXT("{S} me doit de l'argent."), TEXT("{S} owes me money.") },
				{ TEXT("{S} te doit de l'argent, à ce qu'on dit."), TEXT("They say {S} owes you money.") },
				{ TEXT("Je te dois de l'argent, je le sais."), TEXT("I owe you money, I know it.") },
				{ TEXT("Tu me dois de l'argent."), TEXT("You owe me money.") } });
			Table.Add((uint8)EFactType::DoesNotPay, {
				{ TEXT("{S} ne me paie pas ce qui m'est dû."), TEXT("{S} does not pay what I am owed.") },
				{ TEXT("{S} ne te paie pas ce qui t'est dû, à ce qu'on dit."), TEXT("They say {S} does not pay what you are owed.") },
				{ TEXT("Je n'ai pas pu te payer, je le sais."), TEXT("I could not pay you, I know it.") },
				{ TEXT("Tu ne m'as pas {H}|gender(payé,payée). Je ne l'oublie pas."), TEXT("You did not pay me. I do not forget it.") } });
			Table.Add((uint8)EFactType::Usury, {
				{ TEXT("{S} m'a prêté avec usure."), TEXT("{S} lent to me at usury.") },
				{ TEXT("{S} t'a prêté avec usure, à ce qu'on dit."), TEXT("They say {S} lent to you at usury.") },
				{ TEXT("Je t'ai prêté, et j'ai repris davantage."), TEXT("I lent to you, and took back more.") },
				{ TEXT("Tu m'as prêté avec usure. Je ne l'oublie pas."), TEXT("You lent to me at usury. I do not forget it.") } });
			Table.Add((uint8)EFactType::Cheated, {
				{ TEXT("{S} m'a {H}|gender(trompé,trompée) sur la marchandise."), TEXT("{S} cheated me on the goods.") },
				{ TEXT("{S} t'a {H}|gender(trompé,trompée) sur la marchandise, à ce qu'on dit."), TEXT("They say {S} cheated you on the goods.") },
				{ TEXT("Je t'ai {H}|gender(trompé,trompée) sur la marchandise."), TEXT("I cheated you on the goods.") },
				{ TEXT("Tu m'as {H}|gender(trompé,trompée) sur la marchandise. Je ne l'oublie pas."), TEXT("You cheated me on the goods. I do not forget it.") } });
			Table.Add((uint8)EFactType::DearSeller, {
				{ TEXT("{S} m'a vendu bien trop cher."), TEXT("{S} sold to me far too dear.") },
				{ TEXT("{S} t'a vendu bien trop cher, à ce qu'on dit."), TEXT("They say {S} sold to you far too dear.") },
				{ TEXT("Je t'ai vendu cher, je le sais."), TEXT("I sold to you dear, I know it.") },
				{ TEXT("Tu m'as vendu bien trop cher."), TEXT("You sold to me far too dear.") } });
		}
		return Table.Find((uint8)Type);
	}

	FString TalkTextFactLine(const FTalkScene& Scene, const FTalkFact& Known, ETalkLanguage Language)
	{
		if (Known.bDenied) { return TalkTextPick(TalkTextDeny, Language); }
		// Un acte a deux est range par numero : celui des deux qui est la passe devant (« je vois Alis », pas « Alis et moi se voient »).
		FTalkFact F = Known;
		const uint32 There[2] = { Scene.Who[F.Speaker].Name.Id, Scene.Who[1 - F.Speaker].Name.Id };
		if (FactDef((EFactType)F.Type).bBoth && F.Subject.Id != There[0] && (F.Object.Id == There[0] || F.Object.Id == There[1])) { Swap(F.Subject, F.Object); }
		const EFactType Type = (EFactType)F.Type;
		const FTalkFactText& T = TalkTextFact(Type);
		const uint32 Me = Scene.Who[F.Speaker].Name.Id, You = Scene.Who[1 - F.Speaker].Name.Id;
		const uint32 Actor = Type == EFactType::Birth ? F.Object.Id : F.Subject.Id;
		const FTalkPhrase* P = Actor == Me && T.Self.Fr ? &T.Self : Actor == You && T.You.Fr ? &T.You : F.Degree == 0 ? &T.Seen : F.Degree == 1 ? &T.Told : &T.Rumour;
		bool bWhen = P != &T.You;
		if (const FTalkVictimText* V = F.Object.Id == Me || F.Object.Id == You ? TalkTextVictim(Type) : nullptr)
		{
			P = F.Object.Id == Me ? (Actor == You ? &V->YouMe : &V->OtherMe) : (Actor == Me ? &V->MeYou : &V->OtherYou);
			bWhen = P == &V->OtherMe;
		}
		FString Text = TalkTextFormat(TalkTextPick(*P, Language), Scene, F.Speaker, &F, Language);
		if (!Text.IsEmpty() && Type != EFactType::Sick && bWhen && F.DaysAgo != FTalkFact::NoDate)
		{
			const FString When = TalkTextPick(TalkTextWhen[TalkTextWhenIndex(F.DaysAgo)], Language);
			if (Text.Len() + 1 + When.Len() <= TalkScene::MaxChars) { Text += TEXT(" ") + When; }
		}
		return Text;
	}

	FString TalkTextReact(const FTalkScene& Scene, const FTalkFact& F, uint32 Hash, ETalkLanguage Language)
	{
		if (F.bDenied) { return TalkTextPick(TalkTextDenyReact, Language); }
		const EFactType Type = (EFactType)F.Type;
		const int32 Opinion = FactDef(Type).Opinion;
		const bool bSelf = F.Subject.Id == Scene.Who[F.Speaker].Name.Id;
		if (Type == EFactType::Death || Type == EFactType::Sick || Type == EFactType::Killed) { return TalkTextPick(TalkTextSad[Hash % UE_ARRAY_COUNT(TalkTextSad)], Language); }
		if (Opinion < 0) { return TalkTextPick(bSelf ? TalkTextConfess : TalkTextBad[Hash % UE_ARRAY_COUNT(TalkTextBad)], Language); }
		if (Opinion > 0) { return TalkTextPick(TalkTextGood[Hash % UE_ARRAY_COUNT(TalkTextGood)], Language); }
		return TalkTextPick(TalkTextNews[Hash % UE_ARRAY_COUNT(TalkTextNews)], Language);
	}
}

// =====================================================================
//  Noms
// =====================================================================
FString TalkText::FirstName(const FTalkName& Name)
{
	if (Name.bPlayer) { return Name.PlayerName.IsEmpty() ? FString(TEXT("Cet inconnu")) : Name.PlayerName; }
	return TalkTextFirst[Name.bFemale ? 1 : 0][Name.First % 100];
}

FString TalkText::FullName(const FTalkName& Name)
{
	return Name.bPlayer ? FirstName(Name) : FirstName(Name) + TEXT(" ") + TalkTextFamily[Name.Family % UE_ARRAY_COUNT(TalkTextFamily)];
}

bool TalkText::IsKnownName(const FString& Word)
{
	static TSet<FString> Known;
	if (Known.Num() == 0)
	{
		for (int32 s = 0; s < 2; ++s) { for (const TCHAR* N : TalkTextFirst[s]) { Known.Add(FString(N).ToLower()); } }
		for (const TCHAR* N : TalkTextFamily) { Known.Add(FString(N).ToLower()); }
		// Des prenoms qui sont aussi des mots courants : on ne peut rien en conclure.
		for (const TCHAR* N : { TEXT("Reine"), TEXT("Douce"), TEXT("Constance"), TEXT("Clémence"), TEXT("Barbe"), TEXT("Blanche"), TEXT("Flore"), TEXT("Ide") }) { Known.Remove(FString(N).ToLower()); }
	}
	return Known.Contains(Word.ToLower());
}

FString TalkText::JobName(uint8 Job, bool bFemale, ETalkLanguage Language)
{
	const FTalkJobText& J = TalkTextJobs[Job < UE_ARRAY_COUNT(TalkTextJobs) ? Job : 0];
	return Language == ETalkLanguage::English ? J.En : bFemale ? J.Woman : J.Man;
}

// =====================================================================
//  La phrase simple
// =====================================================================
FString TalkText::SimpleLine(const FTalkScene& Scene, int32 Line, ETalkLanguage Language)
{
	if (!Scene.Lines.IsValidIndex(Line)) { return FString(); }
	const FTalkLine& L = Scene.Lines[Line];
	if (Scene.Speech.IsValidIndex(Line) && !Scene.Speech[Line].IsEmpty())   // phase 11E : une phrase d'un discours
	{
		const TCHAR* Code = Language == ETalkLanguage::English ? TEXT("en") : TEXT("fr");
		if (HasSimName(Code, Scene.Speech[Line])) { return SimNameTextIn(Code, Scene.Speech[Line]).Left(TalkScene::MaxChars); }
	}
	const int32 Speaker = L.Who & 1;
	const FTalkPerson& Me = Scene.Who[Speaker];
	const FTalkFact* Fact = Scene.Facts.IsValidIndex(L.Fact) ? &Scene.Facts[L.Fact] : nullptr;
	const uint32 Hash = TalkTextHash(Scene, Line);
	FString Text;
	switch (L.Topic)
	{
	case ETalkTopic::Greet:
	{
		const int32 i = Me.Likes >= 30 ? 3 : Me.Likes <= -20 ? 4 : Scene.Hour < 11 ? 0 : Scene.Hour < 18 ? 1 : 2;
		Text = TalkTextFormat(TalkTextPick(TalkTextGreet[i], Language), Scene, Speaker, nullptr, Language);
		break;
	}
	case ETalkTopic::Fact:  if (Fact) { Text = TalkTextFactLine(Scene, *Fact, Language); } break;
	case ETalkTopic::React: if (Fact) { Text = TalkTextReact(Scene, *Fact, Hash, Language); } break;
	case ETalkTopic::Land:  Text = TalkTextPick(TalkTextLand[Hash % UE_ARRAY_COUNT(TalkTextLand)], Language); break;
	case ETalkTopic::Mood:
		if (Me.Mood < (uint8)EEmotion::Count) { Text = TalkTextFormat(TalkTextPick(TalkTextMood[Me.Mood], Language), Scene, Speaker, nullptr, Language); }
		break;
	default: break;
	}
	// Rien de particulier a dire (ou un fait inconnu) : la saison. Le joueur voit toujours une phrase.
	if (Text.IsEmpty()) { Text = TalkTextPick(TalkTextSeason[Scene.Season & 3][Hash % 3], Language); }
	return Text.Left(TalkScene::MaxChars);
}

bool TalkText::ValidateTables(FString& OutError)
{
	for (int32 s = 0; s < 2; ++s) { for (int32 i = 0; i < 100; ++i) { if (!TalkTextFirst[s][i]) { OutError = FString::Printf(TEXT("prenom %d.%d absent"), s, i); return false; } } }
	// Les deux langues existent, et parlent des memes gens : {S} et {O} d'un cote comme de l'autre.
	auto Check = [&OutError](const FTalkPhrase& P, const FString& Key, bool bOptional)
	{
		if (!P.Fr && !P.En) { if (!bOptional) { OutError = Key + TEXT(" : absente"); } return bOptional; }
		if (!P.Fr || !P.En) { OutError = Key + TEXT(" : une seule langue"); return false; }
		for (const TCHAR* Mark : { TEXT("{S}"), TEXT("{O}"), TEXT("{D}") })
		{
			if (FString(P.Fr).Contains(Mark) != FString(P.En).Contains(Mark)) { OutError = Key + TEXT(" : ") + Mark + TEXT(" manque dans une langue"); return false; }
		}
		return true;
	};
	for (int32 t = 1; t < (int32)EFactType::Count; ++t)
	{
		const FTalkFactText& T = TalkTextFact((EFactType)t);
		const FString Key = FString::Printf(TEXT("Fact.%d"), t);
		if (!Check(T.Seen, Key + TEXT(".Seen"), false) || !Check(T.Told, Key + TEXT(".Told"), false) || !Check(T.Rumour, Key + TEXT(".Rumour"), false)
			|| !Check(T.Self, Key + TEXT(".Self"), true) || !Check(T.You, Key + TEXT(".You"), true)) { return false; }
	}
	return true;
}
