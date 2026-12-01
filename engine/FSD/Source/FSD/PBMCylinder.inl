// Authors the integrated graphics preset's single-section projectile mesh.

// Uses a constant emissive color so the missile stays visible in dark caves.
UMaterial* BuildCylinderMaterial()
{
    auto* Package = CreatePackage(*(FString(Mount) + CylinderMaterialName));
    auto* Material = NewObject<UMaterial>(Package, CylinderMaterialName, RF_Public | RF_Standalone);
    Material->SetShadingModel(MSM_Unlit);
    Material->BlendMode = BLEND_Opaque;

    auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
    Color->Constant = FLinearColor(0.35f, 0.8f, 1.35f);
    Material->Expressions.Add(Color);
    Material->EmissiveColor.Connect(0, Color);
    Material->PostEditChange();
    Save(Material);
    return Material;
}

// Builds a closed octagonal cylinder on the stock rocket mesh's local Y axis.
UStaticMesh* BuildCylinder()
{
    constexpr int32 Sides = 8;        // Eight sides and two caps produce 28 triangles.
    constexpr float HalfLength = 11; // Mesh-space centimeters before the stock 1.2x scale.
    constexpr float Radius = 3.5f;   // Visible shaft radius in the same mesh space.
    const FName Slot(TEXT("Cylinder"));
    const FVector Axis(0, 1, 0);      // The stock mesh component rotates +Y to actor forward.

    FMeshDescription Description;
    FStaticMeshAttributes Attributes(Description);
    Attributes.Register();
    const auto Group = Description.CreatePolygonGroup();
    Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
    auto Positions = Attributes.GetVertexPositions();
    auto Normals = Attributes.GetVertexInstanceNormals();
    auto Tangents = Attributes.GetVertexInstanceTangents();
    auto Signs = Attributes.GetVertexInstanceBinormalSigns();
    auto UVs = Attributes.GetVertexInstanceUVs();

    FVertexID Rings[2][Sides];
    FVertexID Rear[Sides];
    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const float Angle = 2 * PI * Side / Sides;
        const FVector Radial(Radius * FMath::Cos(Angle), 0, Radius * FMath::Sin(Angle));
        Rings[0][Side] = Description.CreateVertex();
        Rings[1][Side] = Description.CreateVertex();
        Positions[Rings[0][Side]] = Radial - Axis * HalfLength;
        Positions[Rings[1][Side]] = Radial + Axis * HalfLength;
        Rear[Sides - 1 - Side] = Rings[0][Side];
    }

    // Gives each face hard normals and a valid UV basis in one material group.
    const auto AddFace = [&](TArrayView<const FVertexID> Corners, const FVector& Normal, const FVector& Tangent) {
        TArray<FVertexInstanceID> Face;
        Face.Reserve(Corners.Num());
        const FVector Bitangent = FVector::CrossProduct(Normal, Tangent);
        for (FVertexID Vertex : Corners)
        {
            const auto Instance = Description.CreateVertexInstance(Vertex);
            const FVector Position = Positions[Vertex];
            Normals[Instance] = Normal;
            Tangents[Instance] = Tangent;
            Signs[Instance] = 1;
            const FVector2D FaceUV(FVector::DotProduct(Position, Tangent), FVector::DotProduct(Position, Bitangent));
            UVs.Set(Instance, 0, FVector2D(0.5f, 0.5f) + FaceUV / (2 * HalfLength));
            Face.Add(Instance);
        }
        Description.CreatePolygon(Group, Face);
    };

    for (int32 Side = 0; Side < Sides; ++Side)
    {
        const int32 Next = (Side + 1) % Sides;
        const FVertexID Face[] = { Rings[0][Side], Rings[0][Next], Rings[1][Next], Rings[1][Side] };
        const FVector Normal = (Positions[Face[0]] + Positions[Face[2]]).GetSafeNormal();
        AddFace(Face, Normal, Axis);
    }
    AddFace(Rear, -Axis, FVector::ForwardVector);
    AddFace(Rings[1], Axis, FVector::ForwardVector);

    auto* Package = CreatePackage(*(FString(Mount) + CylinderMeshName));
    auto* Mesh = NewObject<UStaticMesh>(Package, CylinderMeshName, RF_Public | RF_Standalone);
    Mesh->GetStaticMaterials().Add(FStaticMaterial(BuildCylinderMaterial(), Slot, Slot));
    Mesh->SetNumSourceModels(1);
    auto& BuildSettings = Mesh->GetSourceModel(0).BuildSettings;
    BuildSettings.bRecomputeNormals = false;
    BuildSettings.bRecomputeTangents = false;
    BuildSettings.bGenerateLightmapUVs = false;
    Mesh->CreateMeshDescription(0, MoveTemp(Description));
    Mesh->CommitMeshDescription(0);
    FMeshSectionInfo Section;
    Section.bEnableCollision = false;
    Section.bCastShadow = false;
    Mesh->GetSectionInfoMap().Set(0, 0, Section);
    Mesh->Build(true);

    const auto& LOD = Mesh->GetRenderData()->LODResources[0];
    UE_LOG(LogTemp, Display, TEXT("PBM_CYLINDER triangles=%d sections=%d materialSlots=%d"),
        LOD.GetNumTriangles(), LOD.Sections.Num(), Mesh->GetStaticMaterials().Num());
    Save(Mesh);
    return Mesh;
}
