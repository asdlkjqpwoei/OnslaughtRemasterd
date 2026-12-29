#include "EnemyBatch.h"
#include <imgui_internal.h>

#include <algorithm>
#include <cstring>
#include <execution>
#include <thread>

class EnemyBatch::Mesh final
{
	public:
		Mesh();
		bool Append(ImDrawList* Canvas) const;
		static void Build(const std::unique_ptr<Mesh>& Work);
		void Prepare(const ImDrawList* Canvas, const EnemySprite& Shape);

	private:
		ImDrawListSharedData Data;
		ImDrawList List{&Data};
		EnemySprite Sprite{};
};

EnemyBatch::Mesh::Mesh()
{
	// Reserve once on first use. Larger silhouettes still grow normally.
	List.VtxBuffer.reserve(768);
	List.IdxBuffer.reserve(3072);
}

bool EnemyBatch::Mesh::Append(ImDrawList* Canvas) const
{
	const int Vertices = List.VtxBuffer.Size;
	const int Indices = List.IdxBuffer.Size;

	if (!Indices)
	{
		return true;
	}

	// The scratch list contains only untextured primitives. Never splice
	// callbacks or a second index base if a future painter introduces one.
	if (List.CmdBuffer.Size != 1 || List.CmdBuffer[0].UserCallback || List.CmdBuffer[0].VtxOffset)
	{
		return false;
	}

	Canvas->PrimReserve(Indices, Vertices);
	const unsigned int Base = Canvas->_VtxCurrentIdx;
	std::memcpy(Canvas->_VtxWritePtr, List.VtxBuffer.Data, Vertices * sizeof(ImDrawVert));

	for (int Index = 0; Index < Indices; ++Index)
	{
		Canvas->_IdxWritePtr[Index] = static_cast<ImDrawIdx>(Base + List.IdxBuffer.Data[Index]);
	}

	Canvas->_IdxWritePtr += Indices;
	Canvas->_VtxWritePtr += Vertices;
	Canvas->_VtxCurrentIdx += Vertices;
	return true;
}

void EnemyBatch::Mesh::Build(const std::unique_ptr<Mesh>& Work)
{
	Work->Sprite.Paint(&Work->List);
}

void EnemyBatch::Mesh::Prepare(const ImDrawList* Canvas, const EnemySprite& Shape)
{
	Sprite = Shape;
	// Keep scratch vectors private. Only read the atlas while the UI thread
	// waits in Build(), before any text can change it.
	Data.TexUvWhitePixel = Canvas->_Data->TexUvWhitePixel;
	Data.TexUvLines = Canvas->_Data->TexUvLines;
	Data.TexUvCorners = Canvas->_Data->TexUvCorners;
	Data.CurveTessellationMaxError = Canvas->_Data->CurveTessellationMaxError;
	Data.SetCircleTessellationMaxError(Canvas->_Data->CircleTessellationMaxError);
	List._ResetForNewFrame();
	List.Flags = Canvas->Flags;
	List._SetPixelDensity(Canvas->_InvFringeScale);
}

EnemyBatch::EnemyBatch() = default;

EnemyBatch::~EnemyBatch() = default;

bool EnemyBatch::Append(ImDrawList* Canvas)
{
	return Next < Ready && Pool[Next++]->Append(Canvas);
}

std::size_t EnemyBatch::Begin(std::size_t Count)
{
	Ready = 0;
	Next = 0;
	static const unsigned int Threads = std::thread::hardware_concurrency();

	if (Count < 64 || Threads < 4)
	{
		return 0;
	}

	// Bound retained memory even for modded waves. Extra enemies use the
	// same painter directly on the canvas after the batch.
	return std::min<std::size_t>(Count, 384);
}

void EnemyBatch::Build()
{
	if (Ready)
	{
#ifdef IMGUI_DISABLE_DEBUG_TOOLS
		std::for_each(std::execution::par, Pool.begin(), Pool.begin() + Ready, Mesh::Build);
#else
		// The debug allocator hook updates a single ImGui context.
		std::for_each(Pool.begin(), Pool.begin() + Ready, Mesh::Build);
#endif
	}
}

void EnemyBatch::Queue(const ImDrawList* Canvas, const EnemySprite& Sprite)
{
	if (Ready == Pool.size())
	{
		Pool.push_back(std::make_unique<Mesh>());
	}

	Pool[Ready++]->Prepare(Canvas, Sprite);
}

void EnemyBatch::Reserve(ImDrawList* Canvas) const
{
	if (!Ready)
	{
		return;
	}

	// Reserve in blocks rather than copying the whole field for every additional enemy.
	// Only capacity changes. PrimReserve still decides the 16-bit index boundaries.
	const int Count = static_cast<int>((Ready + 63) / 64 * 64);
	const int Vertices = Count * 896;
	const int Indices = Count * 3584;

	if (Canvas->VtxBuffer.Capacity < Vertices)
	{
		Canvas->VtxBuffer.reserve(Vertices);
		Canvas->_VtxWritePtr = Canvas->VtxBuffer.Data + Canvas->VtxBuffer.Size;
	}

	if (Canvas->IdxBuffer.Capacity < Indices)
	{
		Canvas->IdxBuffer.reserve(Indices);
		Canvas->_IdxWritePtr = Canvas->IdxBuffer.Data + Canvas->IdxBuffer.Size;
	}
}
