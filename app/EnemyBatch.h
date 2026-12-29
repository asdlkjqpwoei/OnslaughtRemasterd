#pragma once

#include <imgui.h>
#include <cstddef>
#include <memory>
#include <vector>

struct EnemySprite
{
	void Paint(ImDrawList* List) const;

	ImVec2 Center;
	double Scale;
	double Angle;
	double Time;
	int Type;
	int Alpha;
	bool Frozen;
};

// Only the independent silhouettes are tessellated off the UI thread.
// The UI still chooses the poses, layers and final index order.
class EnemyBatch final
{
	public:
		EnemyBatch();
		~EnemyBatch();

		bool Append(ImDrawList* Canvas);
		std::size_t Begin(std::size_t Count);
		void Build();
		void Queue(const ImDrawList* Canvas, const EnemySprite& Sprite);
		void Reserve(ImDrawList* Canvas) const;

	private:
		class Mesh;
		std::vector<std::unique_ptr<Mesh>> Pool;
		std::size_t Ready = 0;
		std::size_t Next = 0;
};
