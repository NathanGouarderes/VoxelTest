#pragma once

// Les formes des champs (phase 9), construites une fois par partie. Cm ; X : le long du rang, Z : vers le haut, pied en 0.
// Couleur des sommets : une nuance de gris, multipliee par la couleur de chaque instance ; alpha : prise au vent.
// Inclus par TownFieldsActor.cpp (champs du plan) et TownFieldsSim.cpp (champs du village simule).
#include "CoreMinimal.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Settlement/SettlementTypes.h"
#include "StaticMeshAttributes.h"
#include "TownLife/TownFields.h"

namespace TownFieldMeshes
{
	using SettlementHash::Hash3;
	using SettlementHash::ToFloat01;

	struct FMeshMaker
	{
		FMeshDescription Desc;
		FStaticMeshAttributes Att;
		FPolygonGroupID Group;
		FMeshMaker() : Att(Desc)
		{
			Att.Register();
			Group = Desc.CreatePolygonGroup();
		}

		struct FV { FVector3f P; FVector3f N; FVector4f C; };
		void Tri(const FV& A, const FV& B, const FV& C)
		{
			const FV* V[3] = { &A, &B, &C };
			TArray<FVertexInstanceID> I;
			for (int32 k = 0; k < 3; ++k)
			{
				const FVertexID Id = Desc.CreateVertex();
				Att.GetVertexPositions()[Id] = V[k]->P;
				const FVertexInstanceID In = Desc.CreateVertexInstance(Id);
				Att.GetVertexInstanceNormals()[In] = V[k]->N;
				Att.GetVertexInstanceTangents()[In] = FVector3f(1.f, 0.f, 0.f);
				Att.GetVertexInstanceBinormalSigns()[In] = 1.f;
				Att.GetVertexInstanceColors()[In] = V[k]->C;
				Att.GetVertexInstanceUVs().Set(In, 0, FVector2f(V[k]->P.X, V[k]->P.Y) * 0.01f);
				I.Add(In);
			}
			Desc.CreatePolygon(Group, I);
		}
		void Quad(const FV& A, const FV& B, const FV& C, const FV& D) { Tri(A, B, C); Tri(A, C, D); }

		// Une lame : du pied au bout, de plus en plus fine, qui retombe. Normales vers le haut : l'ensemble prend la
		// lumiere comme un champ, pas comme des lames isolees.
		void Blade(const FVector3f& Foot, const FVector3f& Tip, float W0, float W1, float Shade0, float Shade1, float Droop, int32 Cuts)
		{
			FVector3f Side = FVector3f::CrossProduct(Tip - Foot, FVector3f(0.f, 0.f, 1.f));
			if (!Side.Normalize()) Side = FVector3f(0.f, 1.f, 0.f);
			const FVector3f Face = FVector3f::CrossProduct(Side, Tip - Foot).GetSafeNormal();
			const FVector3f N = (FVector3f(0.f, 0.f, 1.f) + Face * 0.5f).GetSafeNormal();
			FV L0, R0;
			for (int32 k = 0; k <= Cuts; ++k)
			{
				const float T = (float)k / Cuts;
				const FVector3f P = FMath::Lerp(Foot, Tip, T) - FVector3f(0.f, 0.f, Droop * T * T);
				const float W = FMath::Lerp(W0, W1, T) * 0.5f;
				const float S = FMath::Lerp(Shade0, Shade1, T);
				const FVector4f C(S, S, S, T * T);
				const FV L{ P - Side * W, N, C }, R{ P + Side * W, N, C };
				if (k > 0) Quad(L0, R0, R, L);
				L0 = L;
				R0 = R;
			}
		}
		// Un epi : deux losanges croises autour d'un axe.
		void Ear(const FVector3f& A, const FVector3f& B, float W, float Shade, float Wind)
		{
			const FVector3f Dir = (B - A).GetSafeNormal();
			FVector3f S1 = FVector3f::CrossProduct(Dir, FVector3f(0.f, 0.f, 1.f));
			if (!S1.Normalize()) S1 = FVector3f(0.f, 1.f, 0.f);
			const FVector3f S2 = FVector3f::CrossProduct(Dir, S1);
			const FVector3f M = FMath::Lerp(A, B, 0.4f);
			for (int32 k = 0; k < 2; ++k)
			{
				const FVector3f S = k == 0 ? S1 : S2;
				const FVector3f N = (FVector3f(0.f, 0.f, 1.f) + FVector3f::CrossProduct(S, Dir) * 0.6f).GetSafeNormal();
				const FVector4f C(Shade, Shade, Shade, Wind), D(Shade * 0.8f, Shade * 0.8f, Shade * 0.8f, Wind);
				Quad(FV{ A, N, D }, FV{ M + S * W, N, C }, FV{ B, N, C }, FV{ M - S * W, N, C });
			}
		}
		UStaticMesh* Finish(UObject* Outer, const TCHAR* Name, UMaterialInterface* Material)
		{
			UStaticMesh* Mesh = NewObject<UStaticMesh>(Outer, FName(Name), RF_Transient);
			Mesh->GetStaticMaterials().Add(FStaticMaterial(Material, TEXT("Champ"), TEXT("Champ")));
			UStaticMesh::FBuildMeshDescriptionsParams Params;
			Params.bFastBuild = true;
			Params.bMarkPackageDirty = false;
			Params.bCommitMeshDescription = false;
			Params.bBuildSimpleCollision = false;
			TArray<const FMeshDescription*> List;
			List.Add(&Desc);
			Mesh->BuildFromMeshDescriptions(List, Params);
			return Mesh;
		}
	};

	// Tirages d'une forme : toujours les memes.
	struct FDice
	{
		uint32 Seed = 0;
		uint32 K = 0;
		float operator()(float Lo, float Hi) { return Lo + (Hi - Lo) * ToFloat01(Hash3(Seed, K++, 0xF1E1Du)); }
	};

	// Cereale mure, haute d'un metre (l'echelle en fait une pousse). Ble : epi dresse qui penche ; avoine : panicule lache.
	inline void MakeGrain(FMeshMaker& M, bool bOats)
	{
		FDice R{ bOats ? 77u : 11u };
		for (int32 k = 0; k < 15; ++k)
		{
			const float A = R(0.f, UE_TWO_PI), D = R(0.f, 19.f);
			const FVector3f Foot(FMath::Cos(A) * D * 1.2f, FMath::Sin(A) * D * 0.8f, -4.f);
			const float TX = R(-13.f, 13.f), TY = R(-13.f, 13.f), TZ = R(84.f, 102.f);
			const FVector3f Tip = Foot + FVector3f(TX, TY, TZ);
			const float S = R(0.75f, 1.05f);
			M.Blade(Foot, Tip, 1.5f, 0.9f, S * 0.55f, S, 0.f, 2);
			if (bOats)
			{
				for (int32 j = 0; j < 3; ++j)
				{
					const FVector3f At = FMath::Lerp(Foot, Tip, 0.82f + 0.09f * j);
					const float OX = R(-7.f, 7.f), OY = R(-7.f, 7.f), OZ = R(-5.f, 2.f);
					M.Ear(At, At + FVector3f(OX, OY, OZ), 1.4f, S * 1.15f, 1.f);
				}
			}
			else
			{
				const float LX = R(-0.6f, 0.6f), LY = R(-0.6f, 0.6f);
				const FVector3f Lean = (Tip - Foot).GetSafeNormal() * 0.6f + FVector3f(LX, LY, 0.45f);
				M.Ear(Tip - FVector3f(0.f, 0.f, 1.f), Tip + Lean.GetSafeNormal() * 10.f, 1.7f, S * 1.2f, 1.f);
			}
		}
		for (int32 k = 0; k < 10; ++k)   // feuilles du bas
		{
			const float A = R(0.f, UE_TWO_PI), D = R(2.f, 14.f), H = R(42.f, 66.f), S = R(0.75f, 0.95f);
			const FVector3f Foot(FMath::Cos(A) * D, FMath::Sin(A) * D * 0.8f, -4.f);
			M.Blade(Foot, Foot + FVector3f(FMath::Cos(A) * 20.f, FMath::Sin(A) * 20.f, H), 2.8f, 0.5f, 0.5f, S, 14.f, 3);
		}
	}

	// Feves : des tiges garnies de feuilles rondes.
	inline void MakeBeans(FMeshMaker& M)
	{
		FDice R{ 23u };
		for (int32 k = 0; k < 6; ++k)
		{
			const float A = R(0.f, UE_TWO_PI), D = R(0.f, 12.f), TX = R(-9.f, 9.f), TY = R(-9.f, 9.f), TZ = R(78.f, 100.f);
			const FVector3f Foot(FMath::Cos(A) * D, FMath::Sin(A) * D, -4.f);
			const FVector3f Tip = Foot + FVector3f(TX, TY, TZ);
			M.Blade(Foot, Tip, 2.f, 1.2f, 0.45f, 0.7f, 0.f, 1);
			for (int32 j = 0; j < 8; ++j)
			{
				const FVector3f At = FMath::Lerp(Foot, Tip, 0.2f + 0.11f * j);
				const float B = R(0.f, UE_TWO_PI), L = R(11.f, 17.f), Up = R(1.f, 9.f), S0 = R(0.6f, 0.8f), S1 = R(0.85f, 1.1f);
				M.Blade(At, At + FVector3f(FMath::Cos(B) * L, FMath::Sin(B) * L, Up), 9.f, 3.f, S0, S1, 4.f, 2);
			}
		}
	}

	// Chou : des feuilles larges en corolle autour d'une pomme claire.
	inline void MakeCabbage(FMeshMaker& M)
	{
		FDice R{ 31u };
		for (int32 Ring = 0; Ring < 3; ++Ring)
		{
			const int32 N = 8 - Ring;
			for (int32 k = 0; k < N; ++k)
			{
				const float A = UE_TWO_PI * (k + 0.5f * Ring) / N + R(-0.15f, 0.15f);
				const FVector3f Out(FMath::Cos(A), FMath::Sin(A), 0.f);
				const FVector3f Foot = Out * 3.f + FVector3f(0.f, 0.f, 2.f);
				M.Blade(Foot, Foot + Out * (27.f - 8.f * Ring) + FVector3f(0.f, 0.f, 14.f + 11.f * Ring), 12.f, 15.f - 3.f * Ring, 0.5f + 0.12f * Ring, 0.85f + 0.12f * Ring, 4.f - Ring, 3);
			}
		}
		auto At = [](float A, float Rad, float Z, float S)
		{
			const FVector3f D(FMath::Cos(A) * Rad, FMath::Sin(A) * Rad, Z);
			return FMeshMaker::FV{ D, (D - FVector3f(0.f, 0.f, 8.f)).GetSafeNormal(), FVector4f(S, S, S, 0.f) };
		};
		for (int32 k = 0; k < 8; ++k)   // la pomme
		{
			const float A0 = UE_TWO_PI * k / 8, A1 = UE_TWO_PI * (k + 1) / 8;
			M.Quad(At(A0, 10.f, 6.f, 0.8f), At(A1, 10.f, 6.f, 0.8f), At(A1, 11.f, 17.f, 1.1f), At(A0, 11.f, 17.f, 1.1f));
			M.Tri(At(A0, 11.f, 17.f, 1.1f), At(A1, 11.f, 17.f, 1.1f), At(A0, 0.f, 26.f, 1.25f));
		}
	}

	inline void MakeStubble(FMeshMaker& M)
	{
		FDice R{ 41u };
		for (int32 k = 0; k < 14; ++k)
		{
			const float X = R(-22.f, 22.f), Y = R(-13.f, 13.f), TX = R(-4.f, 4.f), TY = R(-4.f, 4.f), H = R(13.f, 22.f), S = R(0.85f, 1.1f);
			const FVector3f Foot(X, Y, -4.f);
			M.Blade(Foot, Foot + FVector3f(TX, TY, H), 1.5f, 1.2f, 0.6f, S, 0.f, 1);
		}
	}

	inline void MakeWeeds(FMeshMaker& M)
	{
		FDice R{ 53u };
		for (int32 k = 0; k < 18; ++k)
		{
			const float A = R(0.f, UE_TWO_PI), D = R(0.f, 24.f), H = R(16.f, 42.f), S = R(0.8f, 1.05f);
			const FVector3f Foot(FMath::Cos(A) * D, FMath::Sin(A) * D, -4.f);
			M.Blade(Foot, Foot + FVector3f(FMath::Cos(A) * 14.f, FMath::Sin(A) * 14.f, H), 2.6f, 0.4f, 0.5f, S, 7.f, 2);
		}
	}

	// Gerbe dressee : liee au milieu, evasee en haut et en bas.
	inline void MakeSheaf(FMeshMaker& M)
	{
		constexpr int32 N = 16;
		auto At = [](int32 Row, int32 Col)
		{
			constexpr float Z[4] = { -2.f, 46.f, 58.f, 100.f }, Rad[4] = { 25.f, 13.f, 13.f, 27.f }, Shade[4] = { 0.65f, 0.8f, 0.8f, 1.f };
			const float A = UE_TWO_PI * Col / N;
			const float Stalk = 0.55f + 0.6f * ToFloat01(Hash3((uint32)(Col % N), 0u, 9u));   // tiges claires et creux sombres
			const float S = (Row == 1 || Row == 2 ? 0.5f : Shade[Row]) * Stalk;
			const FVector3f D(FMath::Cos(A), FMath::Sin(A), 0.25f);
			return FMeshMaker::FV{ FVector3f(D.X * Rad[Row], D.Y * Rad[Row], Z[Row]), D.GetSafeNormal(), FVector4f(S, S, S, 0.f) };
		};
		for (int32 j = 0; j < 3; ++j)
		{
			for (int32 k = 0; k < N; ++k) M.Quad(At(j, k), At(j, k + 1), At(j + 1, k + 1), At(j + 1, k));
		}
		FDice R{ 67u };
		for (int32 k = 0; k < 34; ++k)   // les epis, en bouquet
		{
			const float A = R(0.f, UE_TWO_PI), D = R(0.f, 1.f), H = R(16.f, 30.f), S = R(1.f, 1.25f);
			const FVector3f Out(FMath::Cos(A) * D, FMath::Sin(A) * D, 0.f);
			const FVector3f Foot = Out * 22.f + FVector3f(0.f, 0.f, 88.f);
			const FVector3f Tip = Foot + Out * 13.f + FVector3f(0.f, 0.f, H);
			M.Blade(Foot, Tip, 2.2f, 1.4f, 0.8f, 1.f, 0.f, 1);
			M.Ear(Tip, Tip + (Out + FVector3f(0.f, 0.f, 0.7f)).GetSafeNormal() * 11.f, 2.2f, S, 0.f);
		}
	}

	// Un morceau de sillon : 2 m de long, 80 cm de large, une bosse de terre aux flancs irreguliers.
	inline void MakeRidge(FMeshMaker& M)
	{
		constexpr int32 Cuts = 10, Sides = 6;
		auto Pos = [](int32 c, int32 s)
		{
			constexpr float Y[Sides] = { -40.f, -23.f, -9.f, 8.f, 23.f, 40.f }, Z[Sides] = { -5.f, 4.f, 14.f, 14.f, 5.f, -5.f };
			// Meme profil aux deux bouts : les morceaux se raccordent.
			const uint32 C = (uint32)(c % Cuts);
			const float H = ToFloat01(Hash3(C, (uint32)s, 5u)) - 0.5f, W = ToFloat01(Hash3(C, (uint32)s, 6u)) - 0.5f;
			const bool bEdge = s == 0 || s == Sides - 1;
			return FVector3f(-100.f + 200.f * c / Cuts + (c == 0 || c == Cuts ? 0.f : 7.f * W), Y[s] + (bEdge ? 0.f : 6.f * W), Z[s] + (bEdge ? 0.f : 8.f * H));
		};
		for (int32 c = 0; c < Cuts; ++c)
		{
			for (int32 s = 0; s + 1 < Sides; ++s)
			{
				// Mottes : une normale par face, la lumiere accroche.
				const FVector3f P[4] = { Pos(c, s), Pos(c + 1, s), Pos(c + 1, s + 1), Pos(c, s + 1) };
				FVector3f N = FVector3f::CrossProduct(P[1] - P[0], P[3] - P[0]).GetSafeNormal();
				if (N.Z < 0.f) N = -N;
				const float Sh = (s == 0 || s == Sides - 2 ? 0.72f : 0.95f) + 0.2f * (ToFloat01(Hash3((uint32)c, (uint32)s, 7u)) - 0.5f);
				const FVector4f C(Sh, Sh, Sh, 0.f);
				M.Quad({ P[0], N, C }, { P[3], N, C }, { P[2], N, C }, { P[1], N, C });
			}
		}
	}

	// Pose le long de Along, a plat sur la pente donnee par Side, le dessus TOUJOURS vers le ciel : selon l'orientation du
	// champ, Side est a droite ou a gauche d'Along.
	inline FQuat LieAlong(const FVector& Along, const FVector& Side)
	{
		const bool bLeft = Along.X * Side.Y - Along.Y * Side.X < 0.0;
		return FRotationMatrix::MakeFromXY(Along, bLeft ? -Side : Side).ToQuat();
	}

	// Couleur du couvert selon la culture et la pousse (espace lineaire).
	inline FLinearColor CropColor(ETownCrop Crop, float Growth)
	{
		const FLinearColor Young(0.12f, 0.19f, 0.035f);
		switch (Crop)
		{
		case ETownCrop::Wheat:
		case ETownCrop::Oats:
		{
			const FLinearColor Green(0.085f, 0.14f, 0.028f);
			const FLinearColor Ripe = Crop == ETownCrop::Wheat ? FLinearColor(0.50f, 0.32f, 0.08f) : FLinearColor(0.48f, 0.37f, 0.16f);
			if (Growth < 0.6f) return FMath::Lerp(Young, Green, Growth / 0.6f);
			return FMath::Lerp(Green, Ripe, FMath::SmoothStep(0.f, 1.f, (Growth - 0.6f) / 0.35f));
		}
		case ETownCrop::Beans: return FMath::Lerp(Young, FLinearColor(0.055f, 0.11f, 0.028f), Growth);
		default:               return FMath::Lerp(Young, FLinearColor(0.10f, 0.165f, 0.075f), Growth);   // choux, un peu bleutes
		}
	}
	inline const FLinearColor StrawColor(0.45f, 0.31f, 0.11f);
	inline const FLinearColor WeedColor(0.11f, 0.16f, 0.04f);

	// Hauteur d'une plante (1 = un metre), de la levee a la recolte.
	inline float PlantHeight(ETownCrop Crop, float Growth)
	{
		const float G = FMath::Clamp(Growth, 0.f, 1.f);
		switch (Crop)
		{
		case ETownCrop::Wheat: return 0.07f + 0.98f * FMath::SmoothStep(0.f, 0.75f, G);
		case ETownCrop::Oats:  return 0.07f + 0.90f * FMath::SmoothStep(0.f, 0.75f, G);
		case ETownCrop::Beans: return 0.07f + 0.72f * FMath::SmoothStep(0.f, 0.8f, G);
		default:               return 0.18f + 1.02f * FMath::SmoothStep(0.f, 0.9f, G);   // choux : toute la plante grossit
		}
	}

	// Le couvert de loin : 4 m de long, toute la largeur du lopin, un metre de haut, creuse entre les rangs.
	inline void MakeCanopy(FMeshMaker& M)
	{
		constexpr int32 NX = 8, NY = TownFields::Rows * 2;
		auto At = [](int32 x, int32 y)
		{
			const float Width = (float)(TownFields::Rows * TownFields::RowM * 100.0);
			const bool bRow = (y & 1) != 0;
			const bool bEdge = y == 0 || y == NY;
			const float H = ToFloat01(Hash3((uint32)(x % NX), (uint32)y, 12u));
			const float Z = bEdge ? 0.f : (bRow ? 88.f + 18.f * H : 58.f + 18.f * H);
			const float S = bEdge ? 0.35f : (bRow ? 0.85f + 0.3f * H : 0.55f + 0.1f * H);
			const FVector3f N((H - 0.5f) * 0.5f, y == 0 ? -1.f : (y == NY ? 1.f : 0.f), 1.f);
			return FMeshMaker::FV{ FVector3f(-200.f + 400.f * x / NX, -Width * 0.5f + Width * y / NY, Z), N.GetSafeNormal(), FVector4f(S, S, S, 0.f) };
		};
		for (int32 x = 0; x < NX; ++x)
		{
			for (int32 y = 0; y < NY; ++y) M.Quad(At(x, y), At(x, y + 1), At(x + 1, y + 1), At(x + 1, y));
		}
	}
}
