#pragma once

#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

/** Data/hauler.json, for the tests. */
inline TSharedPtr<FJsonObject> LoadHaulerData()
{
	FString Text;
	TSharedPtr<FJsonObject> Data;
	if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / "Data/hauler.json")))
		FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data);
	return Data;
}

inline FVector JsonVector(const TSharedPtr<FJsonObject>& Object, const FString& Name)
{
	const TArray<TSharedPtr<FJsonValue>>& A = Object->GetArrayField(Name);
	return FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber());
}
