// PeopleSystem.cpp

#include "Systems/PeopleSystem.h"
#include "Data/GolfSaveGame.h"
#include "Systems/GuestSystem.h"
#include "World/MachineModel.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
	// Order of the colors in M_Person and the materials of the people.
	namespace Part { enum { Skin, Shirt, Stripe, Pants, Cap, Hair, Shoes, Glove }; }

	FLinearColor Paint(const TCHAR* hex) { return FLinearColor::FromSRGBColor(FColor::FromHex(hex)); }

	const TCHAR* const faces[UPeopleSystem::faceCount] = { TEXT("SK_Man1"), TEXT("SK_Man2"), TEXT("SK_Man3"), TEXT("SK_Man4"), TEXT("SK_Man5"), TEXT("SK_Man6"),
		TEXT("SK_Woman1"), TEXT("SK_Woman2"), TEXT("SK_Woman3"), TEXT("SK_Woman4"), TEXT("SK_Woman5") };

	// Six tones from three photographs of skin, warmed or darkened a little.
	struct FTone { const TCHAR* skin; FLinearColor tint; const TCHAR* button; };
	const FTone& GetTone(int32 tone)
	{
		static const FTone tones[UPeopleSystem::toneCount] = {
			{ TEXT("caucasian"), FLinearColor(1.10f, 1.06f, 1.03f), TEXT("EDC3A6") }, { TEXT("caucasian"), FLinearColor(0.96f, 0.84f, 0.74f), TEXT("D6A382") },
			{ TEXT("asian"), FLinearColor(1.02f, 0.94f, 0.84f), TEXT("C99772") }, { TEXT("asian"), FLinearColor(0.62f, 0.56f, 0.48f), TEXT("A0714F") },
			{ TEXT("african"), FLinearColor(1.40f, 1.58f, 1.62f), TEXT("7C5038") }, { TEXT("african"), FLinearColor(0.88f, 0.98f, 1.02f), TEXT("5A3627") } };
		return tones[FMath::Clamp(tone, 0, UPeopleSystem::toneCount - 1)];
	}

	const TCHAR* const eyeNames[UPeopleSystem::eyeCount] = { TEXT("brown"), TEXT("brownlight"), TEXT("green"), TEXT("blue"), TEXT("grey") };

	const TCHAR* const menNames[] = { TEXT("Walter"), TEXT("Desmond"), TEXT("Clyde"), TEXT("Omar"), TEXT("Frank"), TEXT("Luis"), TEXT("Harold"), TEXT("Kenji"), TEXT("Marcus"), TEXT("Theo"), TEXT("Vernon"), TEXT("Eddie"),
		TEXT("Samir"), TEXT("Grady"), TEXT("Nolan"), TEXT("Curtis"), TEXT("Hugo"), TEXT("Wes"), TEXT("Albert"), TEXT("Dante"), TEXT("Russell"), TEXT("Ivan"), TEXT("Benny"), TEXT("Cole"), TEXT("Raj"), TEXT("Stan"), TEXT("Miles"), TEXT("Pete"), TEXT("Jorge"), TEXT("Neil"), TEXT("Tobias"), TEXT("Emmett") };
	const TCHAR* const womenNames[] = { TEXT("June"), TEXT("Agnes"), TEXT("Rosa"), TEXT("Hattie"), TEXT("Claire"), TEXT("Imani"), TEXT("Yuki"), TEXT("Beth"), TEXT("Paula"), TEXT("Denise"), TEXT("Sofia"), TEXT("Ruth"),
		TEXT("Tessa"), TEXT("Gloria"), TEXT("Joan"), TEXT("Mei"), TEXT("Vera"), TEXT("Naomi"), TEXT("Carla"), TEXT("Edith"), TEXT("Lena"), TEXT("Ada"), TEXT("Bridget"), TEXT("Simone"), TEXT("Iris"), TEXT("Olive"), TEXT("Pearl"), TEXT("Kim"), TEXT("Dolores"), TEXT("Faye"), TEXT("Anika"), TEXT("Marge") };

	template <typename T>
	T* Find(const FString& name)
	{
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("/Game/Models/People/%s.%s"), *name, *name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}

bool FPersonLook::operator==(const FPersonLook& other) const
{
	return face == other.face && tone == other.tone && isOlder == other.isOlder && hair == other.hair && hairColor == other.hairColor && eyes == other.eyes
		&& hasZip == other.hasZip && hasShorts == other.hasShorts && hasCap == other.hasCap && shirt == other.shirt && trim == other.trim && pants == other.pants && cap == other.cap && shoes == other.shoes;
}

void UPeopleSystem::Initialize(FSubsystemCollectionBase& collection)
{
	Super::Initialize(collection);
	// Ready before the first golfer walks up, so nobody makes the game stutter.
	TArray<FSoftObjectPath> paths;
	for (const TCHAR* face : faces)
	{
		paths.Add(FSoftObjectPath(FString::Printf(TEXT("/Game/Models/People/%s.%s"), face, face)));
	}
	models = UAssetManager::GetStreamableManager().RequestAsyncLoad(paths);
}

// ---------------------------------------------------------------- Lists

FLinearColor UPeopleSystem::GetToneColor(int32 tone, bool isWoman)
{
	return Paint(GetTone(tone).button);
}

FLinearColor UPeopleSystem::GetHairColor(int32 color)
{
	static const TCHAR* colors[hairColorCount] = { TEXT("17110F"), TEXT("38241A"), TEXT("5C3B25"), TEXT("8A5A34"), TEXT("C2935A"), TEXT("8C3F20"), TEXT("8B8782"), TEXT("D8D4CC") };
	return Paint(colors[FMath::Clamp(color, 0, hairColorCount - 1)]);
}

FLinearColor UPeopleSystem::GetEyeColor(int32 color)
{
	static const TCHAR* colors[eyeCount] = { TEXT("4A2D1C"), TEXT("8A5F38"), TEXT("5F7F4A"), TEXT("4E83B0"), TEXT("8A979C") };
	return Paint(colors[FMath::Clamp(color, 0, eyeCount - 1)]);
}

FLinearColor UPeopleSystem::GetClothColor(int32 color)
{
	static const TCHAR* colors[clothCount] = { TEXT("EFE6D4"), TEXT("D9701C"), TEXT("E3A92E"), TEXT("B23A34"), TEXT("B8455F"), TEXT("24364C"), TEXT("2F6FA8"), TEXT("3D6B45"),
		TEXT("23807D"), TEXT("B3A17B"), TEXT("8A7653"), TEXT("6D7278"), TEXT("2B2C30"), TEXT("6B4A86"), TEXT("8FB7D0"), TEXT("E6B3A4") };
	return Paint(colors[FMath::Clamp(color, 0, clothCount - 1)]);
}

FText UPeopleSystem::GetClothName(int32 color)
{
	static const FText names[clothCount] = { NSLOCTEXT("People", "Cream", "Cream"), NSLOCTEXT("People", "Marigold", "Marigold"), NSLOCTEXT("People", "Honey", "Honey"), NSLOCTEXT("People", "Brick", "Brick"),
		NSLOCTEXT("People", "Rose", "Rose"), NSLOCTEXT("People", "Navy", "Navy"), NSLOCTEXT("People", "Lake", "Lake blue"), NSLOCTEXT("People", "Fairway", "Fairway green"), NSLOCTEXT("People", "Teal", "Teal"),
		NSLOCTEXT("People", "Khaki", "Khaki"), NSLOCTEXT("People", "Olive", "Bark"), NSLOCTEXT("People", "Slate", "Slate"), NSLOCTEXT("People", "Coal", "Charcoal"), NSLOCTEXT("People", "Plum", "Plum"),
		NSLOCTEXT("People", "Sky", "Sky"), NSLOCTEXT("People", "Peach", "Peach") };
	return names[FMath::Clamp(color, 0, clothCount - 1)];
}

FLinearColor UPeopleSystem::GetShoeColor(int32 color)
{
	static const TCHAR* colors[shoeCount] = { TEXT("F2EFE8"), TEXT("7A4A2A"), TEXT("2B2927"), TEXT("8E9499") };
	return Paint(colors[FMath::Clamp(color, 0, shoeCount - 1)]);
}

// ---------------------------------------------------------------- The player and the crew

void UPeopleSystem::SetManager(const FPersonLook& look)
{
	if (!(manager == look))
	{
		manager = look;
		onManagerChanged.Broadcast();
	}
}

void UPeopleSystem::PaintSleeves(UStaticMeshComponent* hands)
{
	const UWorld* world = hands ? hands->GetWorld() : nullptr;
	const UGameInstance* gameInstance = world ? world->GetGameInstance() : nullptr;
	if (const UPeopleSystem* people = gameInstance ? gameInstance->GetSubsystem<UPeopleSystem>() : nullptr)
	{
		MachineModel::PaintMesh(*hands, TEXT("Sleeve"), true, GetClothColor(people->manager.shirt));
	}
}

void UPeopleSystem::SetCrewColor(int32 color)
{
	color = FMath::Clamp(color, 0, clothCount - 1);
	if (crewColor != color)
	{
		crewColor = color;
		portraits.Reset();
		films.Reset();
		onCrewChanged.Broadcast();
	}
}

FPersonLook UPeopleSystem::MakeStaff(const FString& staffName) const
{
	static const TSet<FString> women = { TEXT("Colette"), TEXT("Dot"), TEXT("Ginger"), TEXT("Lucille"), TEXT("Maria"), TEXT("Marisol"), TEXT("Nadia"), TEXT("Penny"), TEXT("Priya"), TEXT("Wren"), TEXT("Coach Bea"), TEXT("CoachBea"), TEXT("Bea"),
		TEXT("Mabel"), TEXT("Ines"), TEXT("Thea"), TEXT("Sage"), TEXT("Birdie"), TEXT("Della"), TEXT("Noor"), TEXT("Coach Lin"), TEXT("Rita"), TEXT("Juno"), TEXT("Lulu"), TEXT("Posy") };
	FString first = staffName;
	const bool isWoman = women.Contains(staffName) || (staffName.Split(TEXT(" "), &first, nullptr) && women.Contains(first));

	// A face and hair like any golfer's, and the uniform on top.
	uint32 number = GetTypeHash(staffName);
	FPersonLook look = MakeGolfer(static_cast<int32>(number & 0x7FFFFFFF));
	while (IsWoman(look) != isWoman)
	{
		number = number * 31 + 7;
		look = MakeGolfer(static_cast<int32>(number & 0x7FFFFFFF));
	}
	static const TSet<FString> older = { TEXT("Dot"), TEXT("Gus"), TEXT("Otis"), TEXT("Lucille"), TEXT("Mabel"), TEXT("Floyd"), TEXT("Amos"), TEXT("Rita"), TEXT("Coach Abe"), TEXT("Bernard"), TEXT("Hank"), TEXT("Rusty") };
	static const TSet<FString> younger = { TEXT("Jake"), TEXT("Kyle"), TEXT("Kip"), TEXT("Sage"), TEXT("Lulu"), TEXT("Tucker"), TEXT("Elliot"), TEXT("Zeke"), TEXT("Priya") };
	const bool wasOlder = look.isOlder;
	look.isOlder = older.Contains(staffName) || (look.isOlder && !younger.Contains(staffName));
	if (look.isOlder != wasOlder)
	{
		look.hairColor = look.isOlder ? 6 + number % 2 : number % 4;
	}
	look.hasZip = false;
	look.hasShorts = false;
	look.hasCap = true;
	look.shirt = look.cap = crewColor;
	look.trim = GetClothColor(crewColor).GetLuminance() > 0.45f ? 5 : 0;
	look.pants = crewColor == 9 || crewColor == 10 ? 5 : 9;
	look.shoes = 1;
	return look;
}

// ---------------------------------------------------------------- Golfers

FPersonLook UPeopleSystem::MakeGolfer(int32 number)
{
	const FRandomStream random(number);
	auto pick = [&random](std::initializer_list<int32> list) { return *(list.begin() + random.RandHelper(static_cast<int32>(list.size()))); };
	FPersonLook look;
	look.face = random.FRand() < 0.45f ? firstWoman + random.RandHelper(faceCount - firstWoman) : random.RandHelper(firstWoman);

	// Skin and hair that go with the face.
	const bool isDark = look.face == 1 || look.face == firstWoman + 1;
	const bool isGolden = look.face == 2 || look.face == firstWoman + 2;
	const bool isWarm = look.face == 4 || look.face == firstWoman + 3;
	look.tone = isDark ? pick({ 4, 5 }) : isGolden ? pick({ 2, 2, 3 }) : isWarm ? pick({ 1, 2, 3, 4 }) : pick({ 0, 0, 1, 1 });
	look.isOlder = random.FRand() < 0.3f;
	look.hair = random.RandHelper(hairCount);
	if (!isDark && look.hair == 3 && !IsWoman(look))
	{
		look.hair = random.RandHelper(3);
	}
	look.hairColor = look.isOlder && random.FRand() < 0.75f ? pick({ 6, 6, 7 }) : isDark ? pick({ 0, 0, 1 }) : isGolden || isWarm ? pick({ 0, 0, 1, 2 }) : pick({ 0, 1, 2, 2, 3, 4, 4, 5 });
	look.eyes = isDark || isGolden || isWarm ? pick({ 0, 0, 1 }) : random.RandHelper(eyeCount);

	// Any top, with trim, trousers and a cap that do not fight it.
	look.hasZip = random.FRand() < 0.18f;
	look.hasShorts = !look.hasZip && random.FRand() < 0.45f;
	look.hasCap = random.FRand() < 0.6f;
	look.shirt = random.RandHelper(clothCount);
	const bool isLight = GetClothColor(look.shirt).GetLuminance() > 0.40f;
	look.trim = random.FRand() < 0.35f ? look.shirt : isLight ? pick({ 5, 1, 7, 3, 8 }) : pick({ 0, 0, 2, 14 });
	do
	{
		look.pants = pick({ 0, 9, 9, 10, 5, 11, 12, 5 });
	} while (look.pants == look.shirt);
	look.cap = random.FRand() < 0.4f ? look.shirt : random.FRand() < 0.5f ? look.trim : pick({ 0, 0, 5, 12, 1 });
	look.shoes = pick({ 0, 0, 0, 1, 2, 3 });

	// Nobody in dark clothes from head to toe: from a distance that is only a silhouette.
	const auto isDarkCloth = [](int32 cloth) { return GetClothColor(cloth).GetLuminance() < 0.10f; };
	if (isDarkCloth(look.shirt) && isDarkCloth(look.pants))
	{
		look.pants = number % 3 == 0 ? 0 : 9;
	}
	if (isDarkCloth(look.shirt) && isDarkCloth(look.cap))
	{
		look.cap = look.trim != look.shirt && !isDarkCloth(look.trim) ? look.trim : 0;
	}
	return look;
}

FPersonLook UPeopleSystem::Arrive(int32& outNumber, FString& outName)
{
	outName.Reset();
	const UGuestSystem* guests = GetGameInstance()->GetSubsystem<UGuestSystem>();
	const float reputation = guests ? guests->GetReputation() : 0.5f;

	// A course people like sees more of the same faces.
	TArray<int32> free;
	for (int32 i = 0; i < known.Num(); ++i)
	{
		if (!here.Contains(known[i].look))
		{
			free.Add(i);
		}
	}
	const float likely = FMath::Lerp(0.12f, 0.45f, reputation) * FMath::Min(1.0f, free.Num() / 12.0f);
	if (free.Num() > 0 && FMath::FRand() < likely)
	{
		FKnownGuest& guest = known[free[FMath::RandHelper(free.Num())]];
		++guest.visits;
		outNumber = guest.look;
		outName = guest.name;
		here.Add(outNumber);
		return MakeGolfer(outNumber);
	}

	do
	{
		outNumber = FMath::RandRange(1, MAX_int32 - 1);
	} while (known.ContainsByPredicate([outNumber](const FKnownGuest& guest) { return guest.look == outNumber; }));
	here.Add(outNumber);
	const FPersonLook look = MakeGolfer(outNumber);
	if (FMath::FRand() < knownChance)
	{
		// Names are only used once, so two regulars are never mixed up.
		TArray<FString> names;
		for (const TCHAR* name : IsWoman(look) ? womenNames : menNames)
		{
			if (!known.ContainsByPredicate([name](const FKnownGuest& guest) { return guest.name == name; }))
			{
				names.Add(name);
			}
		}
		if (names.Num() > 0 && known.Num() < maxKnown)
		{
			FKnownGuest& guest = known.AddDefaulted_GetRef();
			guest.name = names[FMath::RandHelper(names.Num())];
			guest.look = outNumber;
			guest.visits = 1;
		}
	}
	return look;
}

void UPeopleSystem::Leave(int32 number)
{
	here.Remove(number);
}

// ---------------------------------------------------------------- Getting dressed

void UPeopleSystem::SetUpMesh(USkeletalMeshComponent& mesh)
{
	mesh.SkinCacheUsage.Init(ESkinCacheUsage::Disabled, 4);
	mesh.bVisibleInRayTracing = false;
	mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void UPeopleSystem::ShowPart(USkeletalMeshComponent& mesh, FName slot, bool isShown)
{
	const int32 index = mesh.GetMaterialIndex(slot);
	const USkeletalMesh* model = mesh.GetSkeletalMeshAsset();
	const FSkeletalMeshRenderData* data = model ? model->GetResourceForRendering() : nullptr;
	if (index == INDEX_NONE || !data)
	{
		return;
	}
	// The simpler models for far away have their parts in another order, so look each one up.
	for (int32 lod = 0; lod < data->LODRenderData.Num(); ++lod)
	{
		const TArray<FSkelMeshRenderSection>& sections = data->LODRenderData[lod].RenderSections;
		const FSkeletalMeshLODInfo* info = model->GetLODInfo(lod);
		for (int32 section = 0; section < sections.Num(); ++section)
		{
			const int32 mapped = info && info->LODMaterialMap.IsValidIndex(section) ? info->LODMaterialMap[section] : INDEX_NONE;
			if ((mapped != INDEX_NONE ? mapped : static_cast<int32>(sections[section].MaterialIndex)) == index)
			{
				mesh.ShowMaterialSection(index, section, isShown, lod);
			}
		}
	}
}

void UPeopleSystem::Dress(USkeletalMeshComponent& mesh, const FPersonLook& look, bool hasClipboard, bool hasGlove)
{
	USkeletalMesh* model = Find<USkeletalMesh>(faces[FMath::Clamp(look.face, 0, faceCount - 1)]);
	if (!model)
	{
		return;
	}
	if (mesh.GetSkeletalMeshAsset() != model)
	{
		mesh.EmptyOverrideMaterials();
		mesh.SetSkeletalMesh(model);
	}

	const FString hair = FString::Printf(TEXT("%s%d"), look.hasCap ? TEXT("CapHair") : TEXT("Hair"), FMath::Clamp(look.hair, 0, hairCount - 1) + 1);
	TSet<FName> worn = { TEXT("Skin"), TEXT("Face"), TEXT("Eyes"), TEXT("Shoes"), FName(*hair), look.hasZip ? TEXT("Zip") : TEXT("Polo"), look.hasShorts ? TEXT("Shorts") : TEXT("Trousers") };
	if (!look.hasZip) { worn.Add(TEXT("Arms")); }
	if (look.hasShorts) { worn.Add(TEXT("Legs")); }
	if (look.hasCap) { worn.Add(TEXT("Cap")); }
	if (hasGlove) { worn.Add(TEXT("Glove")); }
	if (hasClipboard) { worn.Add(TEXT("Clipboard")); }
	for (const FName slot : mesh.GetMaterialSlotNames())
	{
		ShowPart(mesh, slot, worn.Contains(slot));
	}

	const FTone& tone = GetTone(look.tone);
	UMaterialInterface* skin = Find<UMaterialInterface>(FString::Printf(TEXT("MI_Skin_%s_%s_%s"), look.isOlder ? TEXT("old") : TEXT("young"), tone.skin, IsWoman(look) ? TEXT("female") : TEXT("male")));
	for (const FName slot : { FName(TEXT("Skin")), FName(TEXT("Arms")), FName(TEXT("Legs")) })
	{
		mesh.SetMaterialByName(slot, skin);
	}
	mesh.SetMaterialByName(TEXT("Eyes"), Find<UMaterialInterface>(FString(TEXT("MI_Eye_")) + eyeNames[FMath::Clamp(look.eyes, 0, eyeCount - 1)]));

	auto color = [&mesh](int32 part, const FLinearColor& value) { mesh.SetCustomPrimitiveDataVector4(part * 4, FVector4(value)); };
	color(Part::Skin, tone.tint);
	color(Part::Shirt, GetClothColor(look.shirt));
	color(Part::Stripe, GetClothColor(look.trim));
	color(Part::Pants, GetClothColor(look.pants));
	color(Part::Cap, GetClothColor(look.cap));
	color(Part::Hair, GetHairColor(look.hairColor));
	color(Part::Shoes, GetShoeColor(look.shoes));
	color(Part::Glove, Paint(TEXT("EFECE4")));
}

// ---------------------------------------------------------------- Saving

void UPeopleSystem::WriteToSave(UGolfSaveGame& save) const
{
	save.hasPeople = true;
	save.manager = manager;
	save.crewColor = crewColor;
	save.knownGuests = known;
}

void UPeopleSystem::ReadFromSave(const UGolfSaveGame& save)
{
	ResetToNewGame();
	if (save.hasPeople)
	{
		manager = save.manager;
		crewColor = save.crewColor;
		known = save.knownGuests;
		portraits.Reset();
		films.Reset();
	}
	onManagerChanged.Broadcast();
	onCrewChanged.Broadcast();
}

void UPeopleSystem::ResetToNewGame()
{
	manager = FPersonLook();
	crewColor = 7;
	known.Reset();
	here.Reset();
	portraits.Reset();
	films.Reset();
	onManagerChanged.Broadcast();
	onCrewChanged.Broadcast();
}
