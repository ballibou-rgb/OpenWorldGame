// Prueft Welten aus vielen Weltcodes und die Naht zwischen Boden und Grabwuerfeln. Start: Tools/landtest/run.py
#include "OWGGlobe.h"
#include "OWGLand.h"
#include "OWGTerrain.h"
#include "OWGWeather.h"
#include "OWGWorldGenerator.h"
#include "Biomes.inc" // aus Biomes.json erzeugt

static int GErrors = 0;
static void Expect(bool bOk, const std::string& What)
{
	if (!bOk) { ++GErrors; std::printf("FEHLER: %s\n", What.c_str()); }
}

static int32 Tiles = 12; // Kacheln je Seite
constexpr double TileSize = 20000.0;

static TArray<FName> Make(const FString& Code)
{
	TArray<FOWGBiomeSpec> Specs;
	for (const FBiome& B : Biomes) { FOWGBiomeSpec S; S.Name = B.Name; S.Temperature = B.Temperature; S.Layout = B.Layout; Specs.Add(S); }
	TArray<FName> Map = OWGWorldGenerator::GenerateTiles(Code, Specs, Tiles, Tiles);
	TArray<OWGLand::FShape> Shapes;
	for (const FName& Name : Map)
		for (const FBiome& B : Biomes)
			if (Name == FName(B.Name)) { OWGLand::FShape S; S.Base = B.Height; S.Relief = B.Relief; Shapes.Add(S); }
	OWGLand::Generate(OWGWeather::MakeSeed(Code), Shapes, Tiles, Tiles, TileSize);
	return Map;
}

static FVector Center(int32 Tile) { return FVector((Tile % Tiles - (Tiles - 1) * 0.5) * TileSize, (Tile / Tiles - (Tiles - 1) * 0.5) * TileSize, 0.0); }

int main(int argc, char** argv)
{
	if (argc > 3) Tiles = std::atoi(argv[3]);
	if (argc > 2) // Weltcode und Zieldatei: Hoehe und Biom je Punkt ausgeben
	{
		const std::string Text = argv[1];
		const TArray<FName> Map = Make(FString(std::wstring(Text.begin(), Text.end()).c_str()));
		std::FILE* File = std::fopen(argv[2], "w"); std::vector<int> Indices;
		const double Half = Tiles * TileSize / 2, Pixel = Half / 400;
		for (double Y = -Half + 1; Y < Half; Y += Pixel) for (double X = -Half + 1; X < Half; X += Pixel)
		{
			const FVector Bent = OWGLand::Bend(FVector(X, Y, 0));
			const int TileX = FMath::Clamp(FMath::FloorToInt32(Bent.X / TileSize + Tiles * 0.5), 0, Tiles - 1), TileY = FMath::Clamp(FMath::FloorToInt32(Bent.Y / TileSize + Tiles * 0.5), 0, Tiles - 1);
			// Wie OWGBiomeMap::GetBiomeAt: Hohes Land in einer Wasserkachel gehoert zum Biom nebenan.
			auto IsOpen = [&](int32 Tile) { for (const FBiome& B : Biomes) if (Map[Tile] == FName(B.Name)) return B.bOpenWater; return true; };
			int Best = TileY * Tiles + TileX; double Nearest = 1e9;
			if (IsOpen(Best) && OWGLand::GetHeight(X, Y) >= 50)
				for (int DY = -1; DY <= 1; ++DY) for (int DX = -1; DX <= 1; ++DX)
				{
					const int A = TileX + DX, C = TileY + DY; const double Distance = std::hypot(A + 0.5 - Tiles * 0.5 - Bent.X / TileSize, C + 0.5 - Tiles * 0.5 - Bent.Y / TileSize);
					if (A >= 0 && C >= 0 && A < Tiles && C < Tiles && !IsOpen(C * Tiles + A) && Distance < Nearest) { Nearest = Distance; Best = C * Tiles + A; }
				}
			int Index = 0;
			for (const FBiome& B : Biomes) { if (Map[Best] == FName(B.Name)) break; ++Index; }
			std::fprintf(File, "%.0f %d\n", OWGLand::GetHeight(X, Y), Index); Indices.push_back(Index);
		}
		std::fclose(File);
		if (argc > 5) // Drei Ansichten der Kugel nebeneinander, die letzte nur zum Teil aufgedeckt
		{
			std::vector<FColor> Colors; std::FILE* In = std::fopen(argv[4], "r"); int R, G, B;
			while (std::fscanf(In, "%d %d %d", &R, &G, &B) == 3) Colors.push_back(FColor(uint8(R), uint8(G), uint8(B)));
			std::fclose(In);
			const int32 MapSide = int32(std::sqrt(double(Indices.size())));
			TArray<FColor> Flat; Flat.SetNumUninitialized(MapSide * MapSide);
			for (int32 Y = 0; Y < MapSide; ++Y) for (int32 X = 0; X < MapSide; ++X)
			{
				const double A = (X + 0.5) * Half * 2 / MapSide - Half, C = (Y + 0.5) * Half * 2 / MapSide - Half, D = Half * 2 / MapSide;
				Flat[Y * MapSide + X] = OWGGlobe::GetMapColor(Colors[size_t(Indices[size_t(Y * MapSide + X)])], OWGLand::GetHeight(A, C), OWGLand::GetHeight(A - D, C - D));
			}
			constexpr int32 Side = 640; std::vector<uint8> Image(Side * Side * 3 * 3);
			const double Turns[3][3] = { { -0.6, 0.35, 1.0 }, { 1.6, 0.5, 1.0 }, { 0.2, 0.1, 2.2 } };
			for (int View = 0; View < 3; ++View)
			{
				OWGGlobe::FView Eye; Eye.Longitude = Turns[View][0]; Eye.Latitude = Turns[View][1]; Eye.Zoom = Turns[View][2];
				TArray<FColor> Pixels;
				OWGGlobe::Render(Eye, Flat, MapSide, [&](double U, double V) { return View < 2 ? 1.f : float(FMath::Clamp(2.6 - std::hypot(U - 0.53, V - 0.47) * 22, 0.0, 1.0)); }, Side, Pixels);
				for (int32 Y = 0; Y < Side; ++Y) for (int32 X = 0; X < Side; ++X)
				{
					const FColor P = Pixels[Y * Side + X]; uint8* To = &Image[size_t((Y * Side * 3 + View * Side + X) * 3)];
					const uint8 Values[] = { P.R, P.G, P.B }; for (int I = 0; I < 3; ++I) To[I] = uint8((Values[I] * P.A + 14 * (255 - P.A)) / 255);
				}
				// Hin und zurueck: Was in der Mitte liegt, muss auch dort eingezeichnet werden.
				FVector2D Place; const FVector Where(Half * Eye.Longitude / 3.14159265, -Half * Eye.Latitude / 1.5707963, 0);
				if (!Eye.Project(Where, Half, Place) || std::abs(Place.X - 0.5) > 1e-6 || std::abs(Place.Y - 0.5) > 1e-6) { std::printf("FEHLER: Kugel zeigt Orte falsch an\n"); return 1; }
			}
			std::FILE* OutFile = std::fopen(argv[5], "wb"); std::fwrite(Image.data(), 1, Image.size(), OutFile); std::fclose(OutFile);
		}
		return 0;
	}
	std::map<std::wstring, std::vector<double>> Stats; // Land%, max, steil%
	for (Tiles = 12; Tiles <= 32; Tiles += 10) // kleinste, mittlere und groesste Welt
	{
	std::printf("--- %d x %d Kacheln, %.1f km\n", Tiles, Tiles, Tiles * 0.2);
	Stats.clear();
	const int Worlds = (argc > 1 ? std::atoi(argv[1]) : 40) * 12 / Tiles + 1;
	for (int World = 0; World < Worlds; ++World)
	{
		FString Code = World == 0 ? FString(TEXT("MIDGARD")) : OWGWorldGenerator::MakeCode();
		const std::string Label(Code.S.begin(), Code.S.end());
		const TArray<FName> Map = Make(Code);
		double Highest = -1e9;
		int Steep = 0, Total = 0;
		for (int32 Tile = 0; Tile < Tiles * Tiles; ++Tile)
		{
			const FBiome* B = nullptr;
			for (const FBiome& X : Biomes) if (Map[Tile] == FName(X.Name)) B = &X;
			int Dry = 0, Good = 0, All = 0;
			for (double Y = -8000; Y <= 8000; Y += 800)
				for (double X = -8000; X <= 8000; X += 800)
				{
					const FVector P = Center(Tile) + FVector(X, Y, 0);
					const double H = OWGLand::GetHeight(P.X, P.Y);
					const double Slope = std::acos(OWGLand::GetNormal(P.X, P.Y).Z) * 57.2958;
					Highest = std::max(Highest, H); ++All; ++Total; Steep += Slope > 44; Dry += H > 30; Good += H > 100 && Slope < 15;
				}
			auto& S = Stats[B->Name]; if (S.empty()) S = { 0, 0, 0, 1e9 };
			S[0] += double(Dry) / All; S[1] += 1; S[2] += double(Good) / All; S[3] = std::min(S[3], double(Good) / All);
			bool bWater = false;
			// OWGLand::Bend darf das Wasser bis zu 95 m neben die Kachelmitte schieben.
			for (double Y = -9500; Y <= 9500; Y += 500) for (double X = -9500; X <= 9500; X += 500) bWater |= OWGLand::GetHeight(Center(Tile).X + X, Center(Tile).Y + Y) < -150;
			if (B->bOpenWater) Expect(bWater, Label + ": Wasserkachel ohne Wasser");
		}
		// Startbiome brauchen ebenes, trockenes Land
		for (const FBiome& B : Biomes) if (B.bStart)
		{
			int Good = 0;
			for (int32 Tile = 0; Tile < Tiles * Tiles; ++Tile) if (Map[Tile] == FName(B.Name))
				for (double Y = -8000; Y <= 8000; Y += 800) for (double X = -8000; X <= 8000; X += 800)
				{ const FVector P = Center(Tile) + FVector(X, Y, 0); Good += OWGLand::GetHeight(P.X, P.Y) > 100 && OWGLand::GetNormal(P.X, P.Y).Z > std::cos(20 / 57.2958); }
			Expect(Good > 100, Label + ": zu wenig Platz im Startbiom " + std::to_string(Good));
		}
		// Der Fluss muss durchgehend Wasser fuehren: vom Meer aus ueber Punkte mit H < 0 jede Flusskachel erreichen
		const int N = Tiles * 50 + 1; const double Half = Tiles * TileSize / 2; std::vector<char> Seen(size_t(N * N)); std::vector<int> Queue{ 0 }; Seen[0] = 1;
		for (size_t I = 0; I < Queue.size(); ++I)
		{
			const int X = Queue[I] % N, Y = Queue[I] / N; const int DX[] = { 1, -1, 0, 0 }, DY[] = { 0, 0, 1, -1 };
			for (int D = 0; D < 4; ++D)
			{
				const int A = X + DX[D], C = Y + DY[D];
				if (A < 0 || C < 0 || A >= N || C >= N || Seen[size_t(C * N + A)] || OWGLand::GetHeight(A * 400.0 - Half, C * 400.0 - Half) >= 0) continue;
				Seen[size_t(C * N + A)] = 1; Queue.push_back(C * N + A);
			}
		}
		int Rivers = 0, Reached = 0;
		for (int32 Tile = 0; Tile < Tiles * Tiles; ++Tile) if (Map[Tile] == FName(TEXT("River")))
		{
			++Rivers; bool bHit = false; const FVector P = Center(Tile);
			for (int Y = -20; Y <= 20; ++Y) for (int X = -20; X <= 20; ++X)
				bHit |= Seen[size_t((int((P.Y + Half) / 400) + Y) * N + int((P.X + Half) / 400) + X)] != 0;
			Reached += bHit;
		}
		Expect(Rivers == 0 || Reached == Rivers, Label + ": Fluss unterbrochen " + std::to_string(Reached) + "/" + std::to_string(Rivers));
		Expect(Highest < 20000 && Highest > 3000, Label + ": Gipfel " + std::to_string(Highest / 100) + " m");
		Expect(double(Steep) / Total < 0.06, Label + ": zu steil " + std::to_string(100.0 * Steep / Total) + " %");
		if (World < 2) std::printf("%s: Gipfel %.0f m, zu steil zum Gehen %.1f %%, Flusskacheln %d\n", Label.c_str(), Highest / 100, 100.0 * Steep / Total, Rivers);
	}
	for (auto& P : Stats) std::printf("%-16ls trocken %3.0f %%, bequem bebaubar %3.0f %% (schlechteste Kachel %3.0f %%)\n", P.first.c_str(), 100 * P.second[0] / P.second[1], 100 * P.second[2] / P.second[1], 100 * P.second[3]);

	}
	Tiles = 12;

	// Naht: Ein unberuehrter Wuerfel muss genau die Bodenflaeche ergeben, auch am Steilhang.
	Make(TEXT("MIDGARD"));
	std::mt19937 Random(1);
	double Worst = 0; size_t Vertices = 0;
	for (int Round = 0; Round < 300; ++Round)
	{
		const int32 X = int32(Random() % 280) - 140, Y = int32(Random() % 280) - 140;
		const FIntPoint Range = OWGTerrain::GetSurfaceRange(X, Y);
		double Area = 0;
		for (int32 Z = Range.X; Z <= Range.Y; ++Z)
		{
			OWGTerrain::FField Field(FIntVector(X, Y, Z)); OWGTerrain::FMesh Mesh[3]; Field.BuildMesh(300, Mesh);
			const FVector Origin = OWGTerrain::GetOrigin(FIntVector(X, Y, Z));
			Expect(Mesh[1].Vertices.IsEmpty() && Mesh[2].Vertices.IsEmpty(), "unberuehrter Boden ist nicht ganz Gras");
			for (const FVector& V : Mesh[0].Vertices) { Worst = std::max(Worst, std::abs(OWGLand::GetDepth(Origin + V))); ++Vertices; }
			for (int32 T = 0; T < Mesh[0].Triangles.Num(); T += 3)
			{
				const FVector A = Mesh[0].Vertices[Mesh[0].Triangles[T]], B = Mesh[0].Vertices[Mesh[0].Triangles[T + 1]], C = Mesh[0].Vertices[Mesh[0].Triangles[T + 2]];
				const double Twice = (B.X - A.X) * (C.Y - A.Y) - (B.Y - A.Y) * (C.X - A.X);
				Expect(Twice < 1e-3, "Dreieck zeigt nach unten"); Area -= Twice / 2; // Unreal: im Uhrzeigersinn
			}
		}
		Expect(std::abs(Area - 640000) < 50, "Flaeche hat Loecher: " + std::to_string(Area));
	}
	std::printf("Naht: groesste Abweichung %.4f cm bei %zu Punkten\n", Worst, Vertices);
	Expect(Worst < 0.05, "Naht zwischen Boden und Grabwuerfel");

	// Graben und Zuschuetten sind im Gleichgewicht, Kanaele laufen voll
	int32 ShoreX = 0, ShoreY = 0; bool bFound = false;
	for (int32 Y = -100; Y < 100 && !bFound; ++Y) for (int32 X = -140; X < 100 && !bFound; ++X)
		if (OWGLand::IsWetField(X, Y) && !OWGLand::IsWetField(X + 1, Y) && !OWGLand::IsWetField(X + 2, Y) && !OWGLand::IsWetField(X + 3, Y) && !OWGLand::IsWetField(X + 3, Y + 1) && !OWGLand::IsWetField(X + 2, Y + 1) && !OWGLand::IsWetField(X + 2, Y - 1) && !OWGLand::IsWetField(X + 3, Y - 1)) { ShoreX = X; ShoreY = Y; bFound = true; }
	Expect(bFound, "kein Ufer gefunden");
	OWGLand::SetDug(ShoreX + 2, ShoreY, true);
	Expect(!OWGLand::IsWetField(ShoreX + 2, ShoreY), "Grube ohne Verbindung bleibt trocken");
	OWGLand::SetDug(ShoreX + 1, ShoreY, true);
	Expect(OWGLand::IsWetField(ShoreX + 1, ShoreY) && OWGLand::IsWetField(ShoreX + 2, ShoreY), "Kanal laeuft voll");
	OWGLand::SetDug(ShoreX + 1, ShoreY, false);
	Expect(!OWGLand::IsWetField(ShoreX + 2, ShoreY), "Damm legt den Kanal trocken");

	FOWGDig Dig; const FVector Spot(500, 700, OWGLand::GetHeight(500, 700));
	Dig.X = 50; Dig.Y = 70; Dig.Z = int16(Spot.Z / 10); Dig.Radius = 12;
	double Out = 0, Back = 0;
	for (const FIntVector& C : OWGTerrain::GetTouched(Dig))
	{
		OWGTerrain::FField F(C); Out += F.Measure(Dig); F.Apply(Dig);
		FOWGDig Fill = Dig; Fill.bFill = true; Back += F.Measure(Fill);
	}
	std::printf("Loch von 1,2 m Radius: %.2f m3 heraus, %.2f m3 passen wieder hinein\n", -Out, Back);
	Expect(Out < -1.5 && Back >= -Out - 0.01, "Graben und Fuellen passen nicht zusammen");
	std::printf(GErrors ? "%d Fehler\n" : "Gelaende in Ordnung\n", GErrors);
	return GErrors != 0;
}
