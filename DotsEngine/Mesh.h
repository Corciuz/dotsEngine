#pragma once
#include <vector>
#include <glm/glm.hpp>

class Shader;

class Mesh
{
public:
	virtual ~Mesh();
	void Mesh_Setup();
	void Mesh_Render(Shader* aShader, glm::vec3 position);
	void Mesh_RenderInstanced(Shader* aShader, const std::vector<glm::vec3>& positions);
protected:
	virtual void Mesh_CreateMesh();
	std::vector<float> vertices;
	std::vector<unsigned int> indices;
	glm::vec3 color;
private:
	unsigned int VAO, VBO, EBO;
	unsigned int instanceVBO = 0;
};

