#pragma once

#if defined(_DEBUG) || defined(OGSR_TOTAL_DBG)
#define CBUF_ASSERT R_ASSERT
#else
#define CBUF_ASSERT __noop
#endif

// NLC ( xray-monolith PR #736 / Quark 1.5.0, docs/SSS24_UPGRADE_DESIGN.md 9.11 ): write no more than the shader declared.
// HLSL packs the next small constant into the rest of a 16-byte register, so a float4 written into a float / float2 /
// float3 constant overwrote its neighbour ( CBUF_ASSERT is __noop in release ).
IC u32 nlc_cbuf_cls_bytes(const u16 cls, const u32 type_bytes)
{
    switch (cls)
    {
    case RC_1x1: return std::min(type_bytes, 4u);
    case RC_1x2: return std::min(type_bytes, 8u);
    case RC_1x3: return std::min(type_bytes, 12u);
    default: return type_bytes;
    }
}

// NLC: release builds skip CBUF_ASSERT; a write past the buffer is dropped and logged once instead of corrupting memory
IC bool nlc_cbuf_fits(const R_constant* C, const u32 end, const u32 buffer_size)
{
    if (end <= buffer_size)
        return true;
    static bool logged{};
    if (!logged)
    {
        logged = true;
        Msg("! [cbuffer] write of '%s' ends at %u, buffer is %u bytes: dropped ( further cases not logged )", C->name.c_str(), end, buffer_size);
    }
    return false;
}

template <class T>
IC T* dx10ConstantBuffer::Access(const u32 offset)
{
    //	Check buffer size in client code: don't know if actual data will cross buffer boundaries.
    CBUF_ASSERT(offset < m_uiBufferSize);

    BYTE* res = reinterpret_cast<BYTE*>(m_pBufferData) + offset;
    return reinterpret_cast<T*>(res);
}

template <typename T>
IC void dx10ConstantBuffer::set(R_constant* C, R_constant_load& L, const T& A)
{
    if constexpr (std::is_same_v<T, float> || std::is_same_v<T, Fvector2> || std::is_same_v<T, Fvector3> || std::is_same_v<T, Fvector4> || std::is_same_v<T, Fmatrix>)
        CBUF_ASSERT(RC_float == C->type);
    else if constexpr (std::is_same_v<T, int>)
        CBUF_ASSERT(RC_int == C->type);
    else if constexpr (std::is_same_v<T, bool>)
        CBUF_ASSERT(RC_bool == C->type);
    else
        static_assert(false, "something strange with arg typename!");

    if constexpr (std::is_same_v<T, Fmatrix>)
    {
        auto set_matrix = [&](const u32 cnt) {
            CBUF_ASSERT(static_cast<u32>(L.index + cnt * sizeof(Fvector4)) <= m_uiBufferSize);

            Fvector4* it = Access<Fvector4>(L.index);
            for (u32 i{}; i < cnt; ++i)
            {
                const Fvector4 cmp{A.m[0][i], A.m[1][i], A.m[2][i], A.m[3][i]};
                if (m_bChanged || memcmp(&it[i], &cmp, sizeof(*it)))
                {
                    it[i].set(cmp);
                    m_bChanged = true;
                }
            }
        };

        switch (L.cls)
        {
        case RC_2x4: set_matrix(2); break;
        case RC_3x4: set_matrix(3); break;
        case RC_4x4: set_matrix(4); break;
        default: FATAL("Invalid constant run-time-type for '%s'", C->name.c_str());
        }
    }
    else
    {
        if constexpr (std::is_same_v<T, float> || std::is_same_v<T, int> || std::is_same_v<T, bool>)
            CBUF_ASSERT(RC_1x1 == L.cls);
        else if constexpr (std::is_same_v<T, Fvector2>)
            CBUF_ASSERT(RC_1x2 == L.cls);
        else if constexpr (std::is_same_v<T, Fvector3>)
            CBUF_ASSERT(RC_1x3 == L.cls || RC_1x2 == L.cls);
        else if constexpr (std::is_same_v<T, Fvector4>)
            CBUF_ASSERT(RC_1x4 == L.cls || RC_1x3 == L.cls || RC_1x2 == L.cls);

        const u32 bytes = nlc_cbuf_cls_bytes(L.cls, sizeof(T));
        CBUF_ASSERT(static_cast<u32>(L.index + bytes) <= m_uiBufferSize);
        if (!nlc_cbuf_fits(C, static_cast<u32>(L.index) + bytes, m_uiBufferSize))
            return;

        BYTE* it = Access<BYTE>(L.index);
        if (m_bChanged || memcmp(it, &A, bytes))
        {
            CopyMemory(it, &A, bytes);
            m_bChanged = true;
        }
    }
}

template <typename T>
IC void dx10ConstantBuffer::seta(R_constant* C, R_constant_load& L, const u32 e, const T& A)
{
    if constexpr (std::is_same_v<T, Fvector2> || std::is_same_v<T, Fvector3> || std::is_same_v<T, Fvector4> || std::is_same_v<T, Fmatrix>)
        CBUF_ASSERT(RC_float == C->type);
    else
        static_assert(false, "something strange with arg typename!");

    if constexpr (std::is_same_v<T, Fmatrix>)
    {
        auto set_matrix = [&](const u32 cnt) {
            auto base = L.index + cnt * sizeof(Fvector4) * e;
            CBUF_ASSERT((base + cnt * sizeof(Fvector4)) <= m_uiBufferSize);

            Fvector4* it = Access<Fvector4>(base);
            for (u32 i{}; i < cnt; ++i)
            {
                const Fvector4 cmp{A.m[0][i], A.m[1][i], A.m[2][i], A.m[3][i]};
                if (m_bChanged || memcmp(&it[i], &cmp, sizeof(*it)))
                {
                    it[i].set(cmp);
                    m_bChanged = true;
                }
            }
        };

        switch (L.cls)
        {
        case RC_2x4: set_matrix(2); break;
        case RC_3x4: set_matrix(3); break;
        case RC_4x4: set_matrix(4); break;
        default: FATAL("Invalid constant run-time-type for '%s'", C->name.c_str());
        }
    }
    else
    {
        if constexpr (std::is_same_v<T, Fvector2>)
            CBUF_ASSERT(RC_1x2 == L.cls);
        else if constexpr (std::is_same_v<T, Fvector3>)
            CBUF_ASSERT(RC_1x3 == L.cls || RC_1x2 == L.cls);
        else if constexpr (std::is_same_v<T, Fvector4>)
            CBUF_ASSERT(RC_1x4 == L.cls || RC_1x3 == L.cls || RC_1x2 == L.cls);

        const u32 base = L.index + sizeof(Fvector4) * e; //Буфер выровнен по 16 байт, потому здесь смещение на sizeof(Fvector4)
        const u32 bytes = nlc_cbuf_cls_bytes(L.cls, sizeof(T));
        CBUF_ASSERT((base + bytes) <= m_uiBufferSize);
        if (!nlc_cbuf_fits(C, base + bytes, m_uiBufferSize))
            return;

        BYTE* it = Access<BYTE>(base);
        if (m_bChanged || memcmp(it, &A, bytes))
        {
            CopyMemory(it, &A, bytes);
            m_bChanged = true;
        }
    }
}

IC void* dx10ConstantBuffer::AccessDirect(const R_constant_load& L, const u32 DataSize) // this always mark buffer as dirty
{
    //Check buffer size in client code: don't know if actual data will cross buffer boundaries.
    R_ASSERT(static_cast<u32>(L.index) + DataSize <= m_uiBufferSize);

    m_bChanged = true;

    BYTE* res = reinterpret_cast<BYTE*>(m_pBufferData) + L.index;
    return res;
}

IC void dx10ConstantBuffer::SetDirect(const R_constant_load& L, const void* data, const u32 DataSize)
{
    R_ASSERT(static_cast<u32>(L.index) + DataSize <= m_uiBufferSize);

    void* dst = static_cast<BYTE*>(m_pBufferData) + L.index;
    if (m_bChanged || memcmp(dst, data, DataSize))
    {
        CopyMemory(dst, data, DataSize);
        m_bChanged = true;
    }
}

IC void dx10ConstantBuffer::LimitUpload(const u32 size)
{
    VERIFY(size <= m_uiBufferSize);
    m_uiUploadLimit = size;
}
