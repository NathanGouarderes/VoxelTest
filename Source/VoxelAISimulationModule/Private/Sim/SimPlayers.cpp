#include "Sim/SimPlayers.h"
#include "Sim/SimWorld.h"
#include "Npc/PopulationGenerator.h"
#include "Random/SimSeed.h"

DEFINE_LOG_CATEGORY_STATIC(LogSimPlayers, Log, All);

// =====================================================================
//  PERSONNAGES JOUEURS
//  Un joueur a un DOSSIER comme un PNJ (Kind = PlayerCharacter) : les PNJ peuvent s'en souvenir,
//  l'aimer ou le detester. Mais la simulation ne le fait jamais vivre : pas de mort programmee,
//  pas de mariage, pas de metier, pas d'activite. Son lien avec le compte du joueur est un UUID.
//
//  Les Id des joueurs sont pris dans les foyers "du haut" (NextPlayerHousehold descend), les
//  naissances dans les foyers "du bas" (NextBirthHousehold monte) : les deux ne se croisent pas.
// =====================================================================

FNpcId FindPlayerCharacter(const FSimWorld& World, const FGuid& CharacterGuid)
{
	const int32* Index = World.PlayerLinkByGuid.Find(CharacterGuid);
	return Index ? World.PlayerCharacters[*Index].NpcId : FNpcId();
}

FNpcId RegisterPlayerCharacter(FSimWorld& World, const FGuid& CharacterGuid, ENpcSex Sex)
{
	// Idempotent : un personnage deja connu garde son dossier.
	const FNpcId Existing = FindPlayerCharacter(World, CharacterGuid);
	if (Existing.IsValid())
	{
		return Existing;
	}
	if (!CharacterGuid.IsValid())
	{
		UE_LOG(LogSimPlayers, Error, TEXT("RegisterPlayerCharacter : UUID invalide"));
		return FNpcId();
	}

	// Allocation de l'Id : 32 membres par foyer, foyers pris en descendant.
	if (World.NextPlayerMember >= NpcIdLayout::MaxMembers)
	{
		World.NextPlayerMember = 0;
		--World.NextPlayerHousehold;
	}
	if (World.NextPlayerHousehold <= World.NextBirthHousehold)
	{
		UE_LOG(LogSimPlayers, Error, TEXT("Ville %u : plus d'identifiant libre pour un joueur"), World.Params.TownId);
		return FNpcId();
	}
	const FNpcId Id = MakeNpcId(World.Params.TownId, World.NextPlayerHousehold, World.NextPlayerMember);
	++World.NextPlayerMember;

	FNpcRecord Record;
	Record.Identity.Id = Id;
	// La graine depend de l'UUID (pas de l'ordre d'inscription) : meme joueur -> meme graine.
	const uint64 GuidHash = (uint64(CharacterGuid.A) << 32 | CharacterGuid.B) ^ SimSeed::Mix(uint64(CharacterGuid.C) << 32 | CharacterGuid.D);
	Record.Identity.Seed = SimSeed::Combine(SimSeed::Combine(World.WorldSeed, (uint64)ESeedDomain::PlayerCharacter), GuidHash);
	Record.Identity.BirthTime = World.Now - 20 * SimTime::Year;   // adulte par convention ; ne vieillit pas en simulation
	Record.Identity.Sex = Sex;
	Record.Identity.Kind = ENpcKind::PlayerCharacter;
	Record.State.bPresent = false;                                // inscrit ne veut pas dire connecte

	const int32 Index = World.Population.Add(MoveTemp(Record));
	World.IndexById.Add(Id.Value, Index);

	FPlayerCharacterLink Link;
	Link.CharacterGuid = CharacterGuid;
	Link.NpcId = Id;
	const int32 LinkIndex = World.PlayerCharacters.Add(Link);
	World.PlayerLinkByGuid.Add(CharacterGuid, LinkIndex);
	return Id;
}

void SetPlayerPresence(FSimWorld& World, FNpcId Id, bool bPresent, const FIntVector& PositionMeters)
{
	FNpcRecord* Record = World.FindNpc(Id);
	if (!Record || Record->Identity.Kind != ENpcKind::PlayerCharacter)
	{
		UE_LOG(LogSimPlayers, Warning, TEXT("SetPlayerPresence : %u n'est pas un personnage joueur"), Id.Value);
		return;
	}
	Record->State.bPresent = bPresent;
	for (FPlayerCharacterLink& Link : World.PlayerCharacters)    // quelques dizaines au plus : un parcours suffit
	{
		if (Link.NpcId == Id)
		{
			Link.LastPositionMeters = PositionMeters;
			break;
		}
	}
}

void RebuildPlayerIndex(FSimWorld& World)
{
	World.PlayerLinkByGuid.Reset();
	for (int32 i = 0; i < World.PlayerCharacters.Num(); ++i)
	{
		World.PlayerLinkByGuid.Add(World.PlayerCharacters[i].CharacterGuid, i);
	}
}

FArchive& operator<<(FArchive& Ar, FPlayerCharacterLink& Link)
{
	Ar << Link.CharacterGuid;
	Ar << Link.NpcId;
	Ar << Link.LastPositionMeters;
	return Ar;
}
