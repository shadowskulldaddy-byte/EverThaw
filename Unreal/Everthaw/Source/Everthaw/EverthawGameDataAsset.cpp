#include "EverthawGameDataAsset.h"

#include "EverthawData.h"

UEverthawGameDataAsset::UEverthawGameDataAsset()
{
	for (int32 Index = 0; Index < EverthawData::ZoneCount(); ++Index)
	{
		const EverthawData::FZoneInfo Info = EverthawData::GetZone(Index);
		FEverthawZoneSummary Zone;
		Zone.Id = Info.Id;
		Zone.Name = Info.Name;
		Zone.MinLevel = Info.MinLevel;
		Zone.MaxLevel = Info.MaxLevel;
		Zone.Landmark = Info.Landmark;
		Zone.Blurb = Info.Blurb;
		Zones.Add(Zone);
	}
	for (int32 Index = 0; Index < EverthawData::ContractCount(); ++Index)
	{
		const EverthawData::FContractInfo Info = EverthawData::GetContract(Index);
		FEverthawContractSummary Contract;
		Contract.Id = Info.Id;
		Contract.Name = Info.Name;
		Contract.Act = Info.Act;
		Contract.ZoneId = EverthawData::GetZone(Info.ZoneIndex).Id;
		Contract.GiverNpcId = Info.GiverNpcId;
		Contract.RecommendedLevel = Info.RecommendedLevel;
		Contract.Objective = Info.ObjectiveText;
		Contracts.Add(Contract);
	}
	for (int32 Index = 0; Index < EverthawData::ClassCount(); ++Index)
	{
		const EverthawData::FClassInfo Info = EverthawData::GetClass(Index);
		FEverthawClassSummary Class;
		Class.Id = Info.Id;
		Class.Name = Info.Name;
		Class.Role = Info.Role;
		Class.BaseHealth = Info.BaseHealth;
		Class.BasePower = Info.BasePower;
		for (int32 Ability = 0; Ability < 4; ++Ability)
		{
			Class.AbilityNames.Add(EverthawData::GetAbility(Index, Ability).Name);
		}
		Classes.Add(Class);
	}
	for (int32 Index = 0; Index < EverthawData::FactionCount(); ++Index)
	{
		FactionNames.Add(EverthawData::GetFaction(Index).Name);
	}
	for (int32 Index = 0; Index < EverthawData::EndingCount(); ++Index)
	{
		EndingNames.Add(EverthawData::GetEnding(Index).Name);
	}
}
