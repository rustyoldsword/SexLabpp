#pragma once
// The few engine math/scene types the pure headers use, with the engine's rules (world = parent * local), so they can
// be tested without the game or CommonLib.
#include <cmath>
#include <string>
#include <vector>

namespace RE
{
    struct NiPoint3
    {
        float x{ 0 }, y{ 0 }, z{ 0 };
        NiPoint3() = default;
        NiPoint3(float a, float b, float c) : x(a), y(b), z(c) {}
        NiPoint3 operator+(const NiPoint3& o) const { return { x + o.x, y + o.y, z + o.z }; }
        NiPoint3 operator-(const NiPoint3& o) const { return { x - o.x, y - o.y, z - o.z }; }
        NiPoint3 operator*(float s) const { return { x * s, y * s, z * s }; }
        float Dot(const NiPoint3& o) const { return x * o.x + y * o.y + z * o.z; }
        NiPoint3 Cross(const NiPoint3& o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
        float Length() const { return std::sqrt(Dot(*this)); }
    };

    struct NiMatrix3
    {
        float entry[3][3]{ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
        NiPoint3 operator*(const NiPoint3& v) const
        {
            return { entry[0][0] * v.x + entry[0][1] * v.y + entry[0][2] * v.z, entry[1][0] * v.x + entry[1][1] * v.y + entry[1][2] * v.z,
                entry[2][0] * v.x + entry[2][1] * v.y + entry[2][2] * v.z };
        }
        NiMatrix3 operator*(const NiMatrix3& o) const
        {
            NiMatrix3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) r.entry[i][j] = entry[i][0] * o.entry[0][j] + entry[i][1] * o.entry[1][j] + entry[i][2] * o.entry[2][j];
            return r;
        }
        NiMatrix3 Transpose() const
        {
            NiMatrix3 r;
            for (int i = 0; i < 3; ++i)
                for (int j = 0; j < 3; ++j) r.entry[i][j] = entry[j][i];
            return r;
        }
    };

    struct NiTransform
    {
        NiMatrix3 rotate;
        NiPoint3 translate;
        float scale{ 1.0f };
    };

    struct NiUpdateData
    {};

    struct NiAVObject
    {
        std::string name;
        NiAVObject* parent{ nullptr };
        std::vector<NiAVObject*> children;
        NiTransform local, world;

        void Update(NiUpdateData& a_data)
        {
            if (parent) {
                world.rotate = parent->world.rotate * local.rotate;
                world.translate = parent->world.translate + parent->world.rotate * (local.translate * parent->world.scale);
                world.scale = parent->world.scale * local.scale;
            } else {
                world = local;
            }
            for (auto* c : children) c->Update(a_data);
        }
    };

    template <class T>
    struct NiPointer
    {
        T* p{ nullptr };
        NiPointer() = default;
        explicit NiPointer(T* a) : p(a) {}
        T* get() const { return p; }
        T* operator->() const { return p; }
        explicit operator bool() const { return p != nullptr; }
    };
}
