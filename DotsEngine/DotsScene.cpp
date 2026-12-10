#include "DotsScene.h"
#include "DebugLines.h"
#include <Time/Time.h>
#include "Profiler.h"
#include <random>
#include <glm/gtc/random.hpp>
#include <algorithm>
#include <iostream>
#include <cmath>
#include <future>
#include <thread>

Camera* DotsScene::mainCamera;
Shader* DotsScene::sharedShader = nullptr;
Mesh_Sphere* DotsScene::meshCache[4] = { nullptr, nullptr, nullptr, nullptr };

DotsScene::DotsScene()
{
	mainCamera = new Camera();
	flyingCamera = new FlyingCamera(mainCamera);

	mainCamera->SetPosition(glm::vec3(0, 0, bounds * 4));
	sharedShader = new Shader("Assets/Shaders/VertexShader.glsl", "Assets/Shaders/FragmentShader.glsl");
	meshCache[1] = new Mesh_Sphere(1, glm::vec3(1, 0, 0));
	meshCache[2] = new Mesh_Sphere(2, glm::vec3(0, 1, 0));
	meshCache[3] = new Mesh_Sphere(3, glm::vec3(0, 0, 1));
	DotsScene_AllocateGrid();
}
void DotsScene::DotsScene_Render()
{
	ScopedTimer t("Render");

	static std::vector<glm::vec3> positionsByHealth[4];
	for (int i = 1; i <= 3; i++)
		positionsByHealth[i].clear();

	for (auto& dot : dots)
	{
		if (dot.Health >= 1 && dot.Health <= 3)
		positionsByHealth[dot.Health].push_back(dot.position);
	}

	for (int i = 1; i <= 3; i++)
	{
		if (!positionsByHealth[i].empty())
			meshCache[i]->Mesh_RenderInstanced(sharedShader, positionsByHealth[i]);
	}

	DotsScene_DrawBounds();
}

void DotsScene::DotsScene_Update()
{
	{
		ScopedTimer t("Camera");
		flyingCamera->Update();
	}//Handle velocity
	{
		ScopedTimer t("Movement");

		unsigned int threadCount = std::thread::hardware_concurrency();
		if (threadCount == 0) threadCount = 4;
		threadCount = std::min(threadCount, (unsigned int)std::max((size_t)1, dots.size()));

		size_t chunkSize = dots.size() / threadCount;
		std::vector<std::future<void>> futures;

		for (unsigned int t = 0; t < threadCount; t++)
		{
			size_t start = t * chunkSize;
			size_t end = (t == threadCount - 1) ? dots.size() : start + chunkSize;

			futures.push_back(std::async(std::launch::async, [this, start, end]()
				{
					for (size_t i = start; i < end; i++)
					{
						dots[i].position += glm::normalize(dots[i].velocity) * (dotSpeed / dots[i].radius) * Time::deltaTime;
					}
				}));
		}

		for (auto& f : futures)
			f.get();
	}
	{
		ScopedTimer t("Bounds");
	//Handle bounds
	for (auto& dot : dots)
	{
		if (dot.position.x > bounds - dot.radius || dot.position.x < -bounds + dot.radius) dot.velocity.x *= -1;
		if (dot.position.y > bounds - dot.radius || dot.position.y < -bounds + dot.radius) dot.velocity.y *= -1;
		if (dot.position.z > bounds - dot.radius || dot.position.z < -bounds + dot.radius) dot.velocity.z *= -1;

		dot.position.x = glm::clamp(dot.position.x, -bounds + dot.radius, bounds - dot.radius);
		dot.position.y = glm::clamp(dot.position.y, -bounds + dot.radius, bounds - dot.radius);
		dot.position.z = glm::clamp(dot.position.z, -bounds + dot.radius, bounds - dot.radius);
	}
	}
	{
		ScopedTimer t("GridBuild");
		for (int idx : usedCells)
			gridCells[idx].clear();
		usedCells.clear();

		for (size_t i = 0; i < dots.size(); i++)
		{
			int ix = (int)((dots[i].position.x + bounds) / cellSize);
			int iy = (int)((dots[i].position.y + bounds) / cellSize);
			int iz = (int)((dots[i].position.z + bounds) / cellSize);
			ix = glm::clamp(ix, 0, gridDimX - 1);
			iy = glm::clamp(iy, 0, gridDimY - 1);
			iz = glm::clamp(iz, 0, gridDimZ - 1);

			int idx = GridIndex(ix, iy, iz);
			if (gridCells[idx].empty())
				usedCells.push_back(idx);
			gridCells[idx].push_back(i);
		}
	}
	{
		ScopedTimer t("Collision");

		static const int neighborOffsets[13][3] = {
			{1,0,0}, {0,1,0}, {0,0,1},
			{1,1,0}, {1,-1,0},
			{1,0,1}, {1,0,-1},
			{0,1,1}, {0,1,-1},
			{1,1,1}, {1,1,-1}, {1,-1,1}, {1,-1,-1}
		};

		for (int cz = 0; cz < gridDimZ; cz++)
			for (int cy = 0; cy < gridDimY; cy++)
				for (int cx = 0; cx < gridDimX; cx++)
				{
					int idx = GridIndex(cx, cy, cz);
					auto& cellDots = gridCells[idx];
					if (cellDots.empty()) continue;

					// Check pairs within the same cell
					for (size_t i = 0; i < cellDots.size(); i++)
						for (size_t j = i + 1; j < cellDots.size(); j++)
							CheckAndResolveCollision(cellDots[i], cellDots[j]);

					// Check against the 13 "forward" neighbor cells only
					for (auto& off : neighborOffsets)
					{
						int nx = cx + off[0], ny = cy + off[1], nz = cz + off[2];
						if (nx < 0 || nx >= gridDimX || ny < 0 || ny >= gridDimY || nz < 0 || nz >= gridDimZ)
							continue;

						auto& neighborDots = gridCells[GridIndex(nx, ny, nz)];
						for (size_t a : cellDots)
							for (size_t b : neighborDots)
								CheckAndResolveCollision(a, b);
					}
				}
	}
	{
		ScopedTimer t("NanCheck");
	//Look for nan's
	for (auto& dot : dots)
	{
		if (glm::any(glm::isnan(dot.position)))
		{
			std::cout << "NAN FOUND IN DOT" << std::endl;
		}
	}
	}
	{
		ScopedTimer t("DeathRemoval");
	//Handle death, spawn new dot
	std::vector<size_t> toRemove;

	for (size_t i = 0; i < dots.size(); i++)
	{
		if (dots[i].Health <= 0)
		{
			toRemove.push_back(i);
			DotsScene_SpawnRandomDot();
		}
	}
	
	//Handle removal from vector and spawning new dot
	for (int i = toRemove.size() - 1; i >= 0; i--)
	{
		dots.erase(dots.begin() + toRemove[i]);
	}
	}
}

void DotsScene::DotsScene_DrawBounds()
{
	DebugLines::DrawCube(glm::vec3(0, 0, 0), glm::quat(), glm::vec3(bounds, bounds, bounds), glm::vec3(1, 0, 0));
}

void DotsScene::DotsScene_SpawnRandomDot()
{
	glm::vec3 position;
	position.x = RandomFloat(-bounds, bounds);
	position.y = RandomFloat(-bounds, bounds);
	position.z = RandomFloat(-bounds, bounds);

	Dot newDot;
	newDot.Health = 3;
	newDot.ReCreate();

	glm::vec3 velocity = glm::sphericalRand(1.0f);
	newDot.velocity = velocity;
	newDot.position = position;

	dots.push_back(newDot);
}

void DotsScene::DotsScene_SpawnDot(glm::vec3 aPosition, glm::vec3 aVelocity)
{
	Dot newDot;
	newDot.Health = 3;
	newDot.ReCreate();

	newDot.velocity = aVelocity;
	newDot.position = aPosition;

	dots.push_back(newDot);
}

void DotsScene::DotsScene_ClearDots()
{

	dots.clear();

}

float DotsScene::RandomFloat(float min, float max)
{
	static std::random_device rd;
	static std::mt19937 gen(rd());
	std::uniform_real_distribution<float> dist(min, max);
	return dist(gen);
}

void DotsScene::DotsScene_Start()
{
	DotsScene_AllocateGrid();
	for (size_t i = 0; i < dotCount; i++)
	{
		DotsScene_SpawnRandomDot();
	}
}



void DotsScene::DotsScene_AllocateGrid()
{
	float maxRadius = 3.0f;
	size_t estimatedDots = std::max((size_t)1, (size_t)dotCount);

	// Target ~0.5 dots per cell on average, instead of ~1
	float targetCellsNeeded = (float)estimatedDots * 8.0f;
	float idealCellSize = (bounds * 2.0f) / std::cbrt(targetCellsNeeded);

	cellSize = std::max(2.0f * maxRadius, idealCellSize);

	gridDimX = std::max(1, (int)std::ceil((bounds * 2.0f) / cellSize));
	gridDimY = gridDimX;
	gridDimZ = gridDimX;

	gridCells.assign((size_t)gridDimX * gridDimY * gridDimZ, {});
	usedCells.clear();
}



void DotsScene::CheckAndResolveCollision(size_t d1, size_t d2)
{
	if (glm::distance(dots[d1].position, dots[d2].position) < dots[d1].radius + dots[d2].radius)
	{
		glm::vec3 normal = glm::normalize(dots[d2].position - dots[d1].position);

		glm::vec3 relativeVelocity = dots[d1].velocity - dots[d2].velocity;
		float velAlongNormal = glm::dot(relativeVelocity, normal);

		if (velAlongNormal > 0)
		{
			glm::vec3 impulse = velAlongNormal * normal;
			dots[d1].velocity -= impulse;
			dots[d2].velocity += impulse;

			float overlap = (dots[d1].radius + dots[d2].radius) - glm::distance(dots[d1].position, dots[d2].position);
			if (overlap > 0)
			{
				glm::vec3 correction = normal * (overlap * 0.5f);
				dots[d1].position -= correction;
				dots[d2].position += correction;
			}
		}

		dots[d2].Health--;
		dots[d2].ReCreate();

		dots[d1].Health--;
		dots[d1].ReCreate();
	}
}

DotsScene::~DotsScene()
{
	delete sharedShader;
	for (int i = 1; i <= 3; i++)
		delete meshCache[i];
}

void DotsScene::DotsScene_LeaderBoardMode()
{
	// TOUCH THIS AND YOU DO NOT QUALIFY FOR LEADERBOARD
	DotsScene_ClearDots();
	float spacing = 8.0f;
	float volumePerEntity = spacing * spacing * spacing;
	float totalVolume = dotCount * volumePerEntity;
	dotSpeed = 7.0f;
	bounds = cbrt(totalVolume);
	DotsScene_Start();
	// TOUCH THIS AND YOU DO NOT QUALIFY FOR LEADERBOARD
}
