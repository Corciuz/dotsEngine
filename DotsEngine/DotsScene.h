#pragma once
#include "Mesh_Sphere.h"
#include "Shader.h"
#include <vector>
#include <Camera/FlyingCamera.h>
#include <unordered_map>

struct Dot
{
	Mesh_Sphere* mesh = nullptr;
	Shader* shader = nullptr;

	glm::vec3 position;
	glm::vec3 velocity;
	float radius;
	int Health;

	void Dot_Render()
	{
		if (mesh) mesh->Mesh_Render(shader, position);
	}

	void ReCreate();
	
};



class DotsScene
{
public:
	DotsScene();
	~DotsScene();
	void DotsScene_Start();
	void DotsScene_Render();
	void DotsScene_Update();
	void DotsScene_DrawBounds();
	void DotsScene_SpawnRandomDot();
	void DotsScene_SpawnDot(glm::vec3 aPosition, glm::vec3 aVelocity);
	void DotsScene_ClearDots();
	void DotsScene_LeaderBoardMode();
	void DotsScene_AllocateGrid();
	float RandomFloat(float min, float max);
	static Camera* mainCamera;
	static Shader* sharedShader;
	static Mesh_Sphere* meshCache[4];
	int dotCount = 200;
	float bounds = 50.0f;
	float dotSpeed = 5.0f;
private:
	std::vector<Dot> dots;
	FlyingCamera* flyingCamera;
	std::vector<std::vector<size_t>> gridCells;
	std::vector<int> usedCells;
	int gridDimX = 1, gridDimY = 1, gridDimZ = 1;
	float cellSize = 6.0f;
	int GridIndex(int x, int y, int z) const
	{
		return x + y * gridDimX + z * gridDimX * gridDimY;
	}
	void CheckAndResolveCollision(size_t d1, size_t d2);
};
inline void Dot::ReCreate()
{
	switch (Health)
	{
	case 1:
		radius = 1;
		break;
	case 2:
		radius = 2;
		break;
	case 3:
		radius = 3;
		break;
	default:
		mesh = nullptr;
		shader = nullptr;
		break;
	}
	mesh = DotsScene::meshCache[Health];
	shader = DotsScene::sharedShader;
}



