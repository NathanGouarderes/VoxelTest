#pragma once

#include "CoreMinimal.h"
#include "FKiWeb.h"

// =====================================================================
//  Simulation d'une toile de ki : Verlet + XPBD, SANS UObject.
//
//  Ce sont tes fonctions de UKiWebComponent (StepWeb, AdvanceTip, SolveConstraints...),
//  sorties du composant pour deux raisons :
//    - separation donnees / representation : la toile est un calcul, le composant est le
//      lien avec le monde (poignet, voxels, acteurs, dessin) ;
//    - elles se testent hors du moteur, sur un banc d'essai, avec un faux monde.
//  Le monde est vu a travers IKiWebEnvironment : le composant en fournit une version
//  branchee sur les voxels et les acteurs, le banc d'essai une version avec un sol plat.
// =====================================================================

/** Reglages lus par la simulation : copie des UPROPERTY du composant, refaite a chaque Tick. */
struct FKiWebSimSettings
{
	int32 SolverIterations = 10;       // toile tenue : precision maximale, c'est elle qu'on voit
	int32 IdleSolverIterations = 4;    // toile qui pend ou piege : moins precise, beaucoup plus nombreuse
	double DampingPerSecond = 0.5;     // fraction de vitesse gardee apres une seconde (toile tenue)
	double IdleDampingPerSecond = 0.3; // toiles non tenues : elles se calment plus vite, puis s'endorment
	double WebRadius = 2.0;            // cm
	double WebFriction = 0.5;
	double WebCompliance = 0.0;        // XPBD : 0 = inextensible
	double ReelSpeed = 300.0;          // cm/s
	double ParticleMassKg = 0.02;      // masse d'une particule, pour convertir la tension interne en Newtons
	double BreakHoldTime = 0.05;       // s au-dessus de la limite (tension lissee) avant rupture
	double TensionFilterTime = 0.15;   // s : lissage de la tension. Mesure : quand la toile rattrape le personnage,
	                                   // une seule frame monte a ~9 fois la tension du balancement (toile inextensible)
	double SleepSpeed = 10.0;          // cm/s : en dessous, la particule est consideree immobile
	int32 SleepSteps = 60;             // pas calmes d'affilee avant de dormir (0,5 s a 120 Hz)
	double SleepRecheckInterval = 1.5; // s : une toile endormie se reveille a cet intervalle pour un controle
	int32 RecheckSteps = 12;           // duree du controle (0,1 s a 120 Hz)
	double RecheckWakeDistance = 2.0;  // cm : deplacement pendant le controle au-dela duquel elle reste eveillee
	double MinWrapDistance = 200.0;    // cm : un contact plus pres du poignet ne devient pas un pivot
	double AnchoredSlack = 0.02;       // toile A -> B : longueur = distance A-B x (1 + AnchoredSlack)
};

/** Ce que la simulation a besoin de savoir du monde. */
class IKiWebEnvironment
{
public:
	virtual ~IKiWebEnvironment() = default;

	/** Remplit bHasContact / ContactPoint / ContactNormal des particules libres. */
	virtual void DetectContacts(FKiWeb& Web) = 0;

	/** Position monde actuelle d'une ancre mobile. false = ancre perdue. */
	virtual bool ResolveEndpoint(const FKiEndpoint& Endpoint, FVector& OutWorld) = 0;

	virtual FVector GetWristLocation(EKiArm Arm) const = 0;
	virtual FVector GetHolderVelocity() const = 0;
};

namespace KiWebSim
{
	/** Un pas complet d'une toile (ancres mobiles, sommeil, vol, Verlet, contacts, contraintes, tension). */
	void StepWeb(FKiWeb& Web, IKiWebEnvironment& Env, const FKiWebSimSettings& S, double Dt, const FVector& Gravity);

	void WakeWeb(FKiWeb& Web);
	void PutToSleep(FKiWeb& Web, const FKiWebSimSettings& S);

	/** La pointe (index 0) perd son ancre : elle devient libre et retombe. */
	void DetachEnd(FKiWeb& Web);
	/** Le bout cote poignet (dernier index) perd son ancre. */
	void DetachStart(FKiWeb& Web);

	/** Longueur au repos de toute la toile, troncon du poignet compris s'il est tenu. */
	double CurrentRestLength(const FKiWeb& Web);

	/**
	 * Pivot du balancement : la particule la plus proche du poignet qui touche le decor (la toile
	 * s'enroule sur une arete), sinon l'ancre. OutLength = longueur de toile entre ce pivot et le poignet.
	 */
	bool ComputeTether(const FKiWeb& Web, const FKiWebSimSettings& S, FVector& OutPivot, double& OutLength);

	/** Troncon qui cede : le plus tendu, en favorisant ceux qui frottent sur le decor. -1 = rien a couper. */
	int32 ChooseBreakSegment(const FKiWeb& Web);

	/**
	 * Coupe la toile entre les particules Segment et Segment+1.
	 * Web garde le cote ancre [0..Segment] ; OutHandPiece recoit le cote poignet, avec l'attache
	 * du poignet (tenue, epinglee ou en vol). Les deux morceaux sont reveilles.
	 */
	void SplitAt(FKiWeb& Web, int32 Segment, FKiWeb& OutHandPiece);

	// --- Etapes, exposees pour le banc d'essai ---
	bool UpdateMovingAnchors(FKiWeb& Web, IKiWebEnvironment& Env);
	void AdvanceTip(FKiWeb& Web, IKiWebEnvironment& Env, double Dt);
	void AdvanceStartTip(FKiWeb& Web, double Dt, double Slack);
	void IntegrateParticles(FKiWeb& Web, double Dt, const FVector& Gravity, const FKiWebSimSettings& S);
	void ReelWebParticles(FKiWeb& Web, IKiWebEnvironment& Env, double Dt, const FKiWebSimSettings& S);
	void SolveConstraints(FKiWeb& Web, IKiWebEnvironment& Env, double Dt, const FKiWebSimSettings& S);
	void ApplyFriction(FKiWeb& Web, const FKiWebSimSettings& S);
	void FillFromWrist(FKiWeb& Web, IKiWebEnvironment& Env, double Dt);
	void FillBehindStartTip(FKiWeb& Web, double Dt);
	void MeasureTension(FKiWeb& Web, double Dt, const FKiWebSimSettings& S);
	void UpdateSleep(FKiWeb& Web, double Dt, const FKiWebSimSettings& S);

	/**
	 * Replace les particules a L0 d'intervalle le long du chemin REEL de la toile (puis le poignet s'il la tient) :
	 * la longueur au repos devient la longueur reelle. Appelee a l'arrivee de la pointe : pendant le vol,
	 * la pointe (50 cm par pas) etire la chaine, et figer sa longueur theorique raccourcirait la toile d'un coup.
	 */
	void ResampleAlongPath(FKiWeb& Web, const FVector* Wrist);

	/** Toile accrochee aux deux bouts : elle se tend en ligne droite, avec AnchoredSlack de mou. */
	void TightenBetweenEnds(FKiWeb& Web, double Slack);

	void SolveDistanceConstraint(FKiWebParticle& A, FKiWebParticle& B, double RestLength, double AlphaTilde, double& Lambda);
	void SolvePinConstraint(FKiWebParticle& P, const FVector& PinLocation, double RestLength);
	void SolveContactConstraint(FKiWebParticle& P, double Radius);
}
