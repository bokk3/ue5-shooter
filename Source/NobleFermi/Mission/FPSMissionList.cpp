#include "Mission/FPSMissionList.h"
#include "Engine/World.h"
#include "Misc/PackageName.h"

const TArray<FFPSMissionInfo>& FFPSMissionInfo::GetAll()
{
	static const TArray<FFPSMissionInfo> All = {
		{ 1, TEXT("MareEscura"), TEXT("MARÉ ESCURA"), TEXT("DARK TIDE"), TEXT("Jungle and favela, night to dawn"), TEXT("Sneak in, shoot your way out"),
			TEXT("Somebody in the favela guides ships past the coast guard by radio. Cross the jungle, climb down to the square and cut the mast. ")
			TEXT("After that the whole hill knows you are there, and the boat is at the other end."), TEXT("8 MIN") },
		{ 2, TEXT("CargaNegra"), TEXT("CARGA NEGRA"), TEXT("BLACK CARGO"), TEXT("Freighter in a storm, night"), TEXT("Board, sabotage, escape"),
			TEXT("The last radio message was for a freighter. Board it in the storm, stop the engines and find out what is in the hold. ")
			TEXT("The ship rolls, the water rises, and not everybody is leaving."), TEXT("11 MIN") },
		{ 3, TEXT("BaiaBrava"), TEXT("BAÍA BRAVA"), TEXT("WILD BAY"), TEXT("Beach and fishing huts, foggy dawn"), TEXT("Hunted, with only a pistol"),
			TEXT("You wake up on the sand with a pistol and something on your back that makes time stutter. They are already looking for you, ")
			TEXT("and the tide is coming in."), TEXT("9 MIN"), TEXT("W06_Spectre45"), TEXT("W02_VK74") },
		{ 4, TEXT("FerroVelho"), TEXT("FERRO VELHO"), TEXT("SCRAPYARD"), TEXT("Container port, grey afternoon"), TEXT("Three targets, in your own order"),
			TEXT("Three things in this port keep the Companhia running: fuel, a crane and a server. You decide which goes first. ")
			TEXT("What you do first changes the rest."), TEXT("10 MIN") },
		{ 5, TEXT("RochaVelha"), TEXT("ROCHA VELHA"), TEXT("OLD ROCK"), TEXT("The first favela again, hot midday"), TEXT("Climb up, bring someone down"),
			TEXT("Tomé built the core and ran away from the people who paid for it. He is hiding on the hill where it all began. ")
			TEXT("Get him down alive, with a helicopter over the roofs."), TEXT("9 MIN") },
		{ 6, TEXT("Pista9"), TEXT("PISTA 9"), TEXT("RUNWAY 9"), TEXT("Jungle airstrip, golden evening"), TEXT("A loud attack, then defend"),
			TEXT("No more sneaking. The second core leaves in ten minutes. Break through the tree line, blow up the fuel and stop a plane ")
			TEXT("that is already rolling."), TEXT("10 MIN") },
		{ 7, TEXT("CamaraZero"), TEXT("CÂMARA ZERO"), TEXT("CHAMBER ZERO"), TEXT("Laboratory under a dam"), TEXT("The same rooms, in two times"),
			TEXT("This is where the cores were made. The same corridor, twice: now, dark and flooded, and then, on the day of the accident. ")
			TEXT("A door that is jammed now is open then."), TEXT("10 MIN") },
		{ 8, TEXT("MareCheia"), TEXT("MARÉ CHEIA"), TEXT("HIGH TIDE"), TEXT("Oil platform, storm to sunrise"), TEXT("Everything you have learned"),
			TEXT("It began at sea, at night, so it ends there. On the platform they switch on the second core. The voice from the first radio ")
			TEXT("is waiting for you."), TEXT("12 MIN") },
	};
	return All;
}

const TCHAR* FFPSMissionInfo::GetActName() const
{
	static const TCHAR* Names[] = { TEXT("THE CARGO"), TEXT("THE BUYER"), TEXT("THE MACHINE") };
	return Names[GetAct() - 1];
}

bool FFPSMissionInfo::IsPlayable() const
{
	return FPackageName::DoesPackageExist(GetMap());
}

const FFPSMissionInfo* FFPSMissionInfo::Find(FName Id)
{
	return GetAll().FindByPredicate([Id](const FFPSMissionInfo& Mission) { return Id == FName(Mission.Id); });
}

const FFPSMissionInfo* FFPSMissionInfo::FindByWorld(const UWorld* World)
{
	const FString Map = World ? UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) : FString();
	return GetAll().FindByPredicate([&Map](const FFPSMissionInfo& Mission) { return Mission.GetMap() == Map; });
}
