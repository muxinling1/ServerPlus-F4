#pragma once

#include <cstddef>

using RecvVarProxyFn = void(*)(const void* pData, void* pStruct, void* pOut);

// CRecvProxyData: m_Value.m_Int @+4, m_ObjectID @+24
struct RecvProxyDataPod {
	const void* recvProp;
	int valueInt;
	int pad0[2];
	int valueType;
	int element;
	int objectId;
};

static_assert(offsetof(RecvProxyDataPod, valueInt) == 4, "x86 recv proxy value layout");
static_assert(offsetof(RecvProxyDataPod, objectId) == 24, "x86 recv proxy object ID layout");
