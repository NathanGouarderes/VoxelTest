#include "Sim/SimCalendar.h"

// L'annee du calendrier DOIT etre celle de la simulation des PNJ (ages, naissances).
static_assert(SimTime::Year == SimCalendar::DaysPerYear * SimTime::Day, "SimCalendar et SimTime::Year divergent");

// Espace de noms NOMME : le build unity colle plusieurs .cpp ensemble, un nom anonyme pourrait entrer en collision.
namespace SimCalendarPrivate
{
	// Longueur des mois d'une annee de 365 jours (fevrier a toujours 28 jours).
	constexpr int32 MonthLengths[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };

	// Premier jour (0 .. 364) de chaque saison, dans l'ordre de ESimSeason :
	// hiver 21 decembre (334 + 20), printemps 20 mars (59 + 19), ete 21 juin (151 + 20), automne 22 septembre (243 + 21).
	constexpr int32 SeasonStart[(int32)ESimSeason::Count] = { 354, 78, 171, 264 };

	// Ordre chronologique dans l'annee, a partir du 1er janvier : hiver (fin), printemps, ete, automne, hiver.
	// Sert a trouver la saison suivante pour calculer une longueur.
	constexpr ESimSeason NextSeason[(int32)ESimSeason::Count] =
	{
		ESimSeason::Spring,   // apres l'hiver
		ESimSeason::Summer,   // apres le printemps
		ESimSeason::Autumn,   // apres l'ete
		ESimSeason::Winter    // apres l'automne
	};

	// Division entiere arrondie vers -infini : une date AVANT l'origine reste juste
	// (en C++, -1 / 86400 vaut 0, alors que la seconde -1 appartient au jour -1).
	int64 FloorDiv64(int64 A, int64 B)
	{
		const int64 Q = A / B;
		return ((A % B) != 0 && ((A < 0) != (B < 0))) ? Q - 1 : Q;
	}

	// Ecart en jours de From a To en avancant dans l'annee (0 .. 364).
	int32 DaysForward(int32 From, int32 To)
	{
		return (To - From + SimCalendar::DaysPerYear) % SimCalendar::DaysPerYear;
	}

	constexpr double DegToRad = UE_DOUBLE_PI / 180.0;
	constexpr double RadToDeg = 180.0 / UE_DOUBLE_PI;
	constexpr double AxialTiltDeg = 23.44;          // inclinaison de l'axe de la Terre
	constexpr double HorizonRefractionDeg = -0.833; // le soleil "se leve" quand son centre est 0.833 degre sous l'horizon
}

ESimSeason SimCalendar::SeasonOfDay(int32 DayOfYear0)
{
	using namespace SimCalendarPrivate;
	// Les bornes sont croissantes dans l'annee : printemps 78 < ete 171 < automne 264 < hiver 354.
	if (DayOfYear0 >= SeasonStart[(int32)ESimSeason::Winter]) { return ESimSeason::Winter; }   // 21 .. 31 decembre
	if (DayOfYear0 >= SeasonStart[(int32)ESimSeason::Autumn]) { return ESimSeason::Autumn; }
	if (DayOfYear0 >= SeasonStart[(int32)ESimSeason::Summer]) { return ESimSeason::Summer; }
	if (DayOfYear0 >= SeasonStart[(int32)ESimSeason::Spring]) { return ESimSeason::Spring; }
	return ESimSeason::Winter;                                                                  // 1er janvier .. 19 mars
}

int32 SimCalendar::SeasonStartDay(ESimSeason Season)
{
	return SimCalendarPrivate::SeasonStart[(int32)Season];
}

int32 SimCalendar::SeasonLengthDays(ESimSeason Season)
{
	using namespace SimCalendarPrivate;
	// Hiver 89 jours, printemps 93, ete 93, automne 90 : total 365.
	return DaysForward(SeasonStart[(int32)Season], SeasonStart[(int32)NextSeason[(int32)Season]]);
}

const TCHAR* SimCalendar::SeasonName(ESimSeason Season)
{
	switch (Season)
	{
	case ESimSeason::Winter: return TEXT("hiver");
	case ESimSeason::Spring: return TEXT("printemps");
	case ESimSeason::Summer: return TEXT("ete");
	case ESimSeason::Autumn: return TEXT("automne");
	default:                 return TEXT("?");
	}
}

const TCHAR* SimCalendar::MonthName(int32 Month0)
{
	static const TCHAR* Names[12] =
	{
		TEXT("janvier"), TEXT("fevrier"), TEXT("mars"), TEXT("avril"), TEXT("mai"), TEXT("juin"),
		TEXT("juillet"), TEXT("aout"), TEXT("septembre"), TEXT("octobre"), TEXT("novembre"), TEXT("decembre")
	};
	return (Month0 >= 0 && Month0 < 12) ? Names[Month0] : TEXT("?");
}

FSimDate SimCalendar::ToDate(FSimTime T)
{
	using namespace SimCalendarPrivate;
	FSimDate D;

	const int64 DayIndex = FloorDiv64(T, SimTime::Day);            // jours ecoules depuis l'origine
	const int64 SecondOfDay = T - DayIndex * SimTime::Day;         // 0 .. 86399, meme si T < 0

	D.Year = FloorDiv64(DayIndex, DaysPerYear);
	D.DayOfYear = (int32)(DayIndex - D.Year * DaysPerYear);        // 0 .. 364

	// Mois : on retire la longueur des mois entiers deja passes.
	int32 Rest = D.DayOfYear;
	int32 Month = 0;
	while (Month < 11 && Rest >= MonthLengths[Month])
	{
		Rest -= MonthLengths[Month];
		++Month;
	}
	D.Month = Month;
	D.DayOfMonth = Rest + 1;

	D.Hour = (int32)(SecondOfDay / SimTime::Hour);
	D.Minute = (int32)((SecondOfDay / 60) % 60);
	D.Second = (int32)(SecondOfDay % 60);

	D.Season = SeasonOfDay(D.DayOfYear);
	D.DayOfSeason = DaysForward(SeasonStart[(int32)D.Season], D.DayOfYear);
	D.SeasonLength = SeasonLengthDays(D.Season);
	return D;
}

FSimTime SimCalendar::FromDate(int64 Year, int32 DayOfYear0, int32 Hour, int32 Minute)
{
	return (Year * DaysPerYear + DayOfYear0) * SimTime::Day + (FSimTime)Hour * SimTime::Hour + (FSimTime)Minute * 60;
}

FString SimCalendar::FormatDate(FSimTime T)
{
	const FSimDate D = ToDate(T);
	return FString::Printf(TEXT("an %lld, %d %s, %02d:%02d:%02d (%s, jour %d/%d)"),
		D.Year, D.DayOfMonth, MonthName(D.Month), D.Hour, D.Minute, D.Second,
		SeasonName(D.Season), D.DayOfSeason + 1, D.SeasonLength);
}

FSimSunState SimCalendar::ComputeSun(double GameSeconds, double LatitudeDeg)
{
	using namespace SimCalendarPrivate;
	FSimSunState S;

	// Jour de l'annee et heure avec fraction (FloorToDouble : juste aussi avant l'origine).
	const double DayIndex = FMath::FloorToDouble(GameSeconds / (double)SimTime::Day);
	const double HourOfDay = (GameSeconds - DayIndex * (double)SimTime::Day) / (double)SimTime::Hour;
	const double DayOfYear = DayIndex - FMath::FloorToDouble(DayIndex / DaysPerYear) * DaysPerYear;

	// Latitude bornee : aux poles exacts, cos(latitude) = 0 rend le lever indefini.
	const double Phi = FMath::Clamp(LatitudeDeg, -89.9, 89.9) * DegToRad;

	// Declinaison : -23.44 degres vers le 21 decembre, +23.44 vers le 21 juin.
	// Le "+ 10" aligne le minimum sur le solstice d'hiver (10 jours avant le 1er janvier).
	const double Decl = -AxialTiltDeg * DegToRad * FMath::Cos(2.0 * UE_DOUBLE_PI * (DayOfYear + 10.0) / DaysPerYear);

	// Angle horaire : 0 a midi, 15 degres par heure, negatif le matin.
	const double H = (HourOfDay - 12.0) * 15.0 * DegToRad;

	const double SinPhi = FMath::Sin(Phi), CosPhi = FMath::Cos(Phi);
	const double SinDecl = FMath::Sin(Decl), CosDecl = FMath::Cos(Decl);
	const double CosH = FMath::Cos(H);

	// Direction du soleil dans le repere local est / nord / haut (vecteur unitaire par construction).
	// Le matin (H < 0), DirEast > 0 : le soleil se leve a l'est. A midi, DirNorth < 0 : il est au sud.
	S.DirEast = -CosDecl * FMath::Sin(H);
	S.DirNorth = CosPhi * SinDecl - SinPhi * CosDecl * CosH;
	S.DirUp = SinPhi * SinDecl + CosPhi * CosDecl * CosH;

	S.ElevationDeg = FMath::Asin(FMath::Clamp(S.DirUp, -1.0, 1.0)) * RadToDeg;
	double Azimuth = FMath::Atan2(S.DirEast, S.DirNorth) * RadToDeg;   // 0 = nord, 90 = est
	if (Azimuth < 0.0) { Azimuth += 360.0; }
	S.AzimuthDeg = Azimuth;
	S.DeclinationDeg = Decl * RadToDeg;

	// Lever et coucher : angle horaire H0 ou la hauteur vaut la refraction de l'horizon.
	const double CosH0 = (FMath::Sin(HorizonRefractionDeg * DegToRad) - SinPhi * SinDecl) / (CosPhi * CosDecl);
	if (CosH0 >= 1.0)
	{
		// Nuit polaire : le soleil ne passe jamais au-dessus de l'horizon ce jour-la.
		S.SunriseHour = 12.0;
		S.SunsetHour = 12.0;
		S.DayLengthHours = 0.0;
	}
	else if (CosH0 <= -1.0)
	{
		// Jour polaire : le soleil ne se couche pas.
		S.SunriseHour = 0.0;
		S.SunsetHour = 24.0;
		S.DayLengthHours = 24.0;
	}
	else
	{
		const double H0Hours = FMath::Acos(CosH0) * RadToDeg / 15.0;
		S.SunriseHour = 12.0 - H0Hours;
		S.SunsetHour = 12.0 + H0Hours;
		S.DayLengthHours = 2.0 * H0Hours;
	}
	return S;
}
