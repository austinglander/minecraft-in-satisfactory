#include "Link.h"

#include "SatisCraftory.h"

#include <atomic>
#include <cstring>
#include <string>
#include <vector>

#include "Windows/AllowWindowsPlatformTypes.h"
#include <Windows.h>
#include <sddl.h>
#include "Windows/HideWindowsPlatformTypes.h"

namespace satiscraftory
{
	namespace
	{
		template <class T>
		std::atomic_ref<T> Atomic(T& Value)
		{
			return std::atomic_ref<T>(Value);
		}

		constexpr uint64 kMcTimeoutMs = 3000;

		// Who may open the shared memory: this Windows user (and the system and administrators), at
		// normal integrity. Said explicitly because a Satisfactory run as administrator would
		// otherwise make it administrators-only, and Minecraft (never elevated) couldn't open it.
		// Free with LocalFree.
		PSECURITY_DESCRIPTOR SharedWithThisUser()
		{
			std::wstring Sddl = L"D:P(A;;GA;;;SY)(A;;GA;;;BA)";
			HANDLE Token = nullptr;
			if (::OpenProcessToken(::GetCurrentProcess(), TOKEN_QUERY, &Token)) {
				DWORD Size = 0;
				::GetTokenInformation(Token, TokenUser, nullptr, 0, &Size);
				std::vector<uint8> Buffer(Size);
				if (Size && ::GetTokenInformation(Token, TokenUser, Buffer.data(), Size, &Size)) {
					LPWSTR Sid = nullptr;
					if (::ConvertSidToStringSidW(reinterpret_cast<TOKEN_USER*>(Buffer.data())->User.Sid, &Sid)) {
						Sddl += std::wstring(L"(A;;GA;;;") + Sid + L")";
						::LocalFree(Sid);
					}
				}
				::CloseHandle(Token);
			}
			Sddl += L"S:(ML;;NW;;;ME)";
			PSECURITY_DESCRIPTOR Descriptor = nullptr;
			if (!::ConvertStringSecurityDescriptorToSecurityDescriptorW(Sddl.c_str(), SDDL_REVISION_1, &Descriptor, nullptr)) {
				UE_LOG(LogSatisCraftory, Warning, TEXT("shared memory: couldn't build its access rules (%u); using the defaults"), ::GetLastError());
				return nullptr;
			}
			return Descriptor;
		}
	}

	FLink& FLink::Get()
	{
		static FLink Link;
		return Link;
	}

	bool FLink::Create()
	{
		if (Base) {
			return true;
		}
		const uint64 Size = proto::kMappingBytes;
		SECURITY_ATTRIBUTES Access{ sizeof(Access), SharedWithThisUser(), 0 };
		HANDLE Handle = ::CreateFileMappingW(INVALID_HANDLE_VALUE, Access.lpSecurityDescriptor ? &Access : nullptr, PAGE_READWRITE,
			static_cast<DWORD>(Size >> 32), static_cast<DWORD>(Size & 0xFFFFFFFF), proto::kMappingName);
		const DWORD Created = ::GetLastError();
		if (Access.lpSecurityDescriptor) {
			::LocalFree(Access.lpSecurityDescriptor);
		}
		if (!Handle) {
			UE_LOG(LogSatisCraftory, Error, TEXT("CreateFileMapping failed (%u)"), Created);
			return false;
		}
		const bool bExisted = Created == ERROR_ALREADY_EXISTS;
		Base = static_cast<uint8*>(::MapViewOfFile(Handle, FILE_MAP_ALL_ACCESS, 0, 0, 0));
		if (!Base) {
			UE_LOG(LogSatisCraftory, Error, TEXT("MapViewOfFile failed (%u)"), ::GetLastError());
			::CloseHandle(Handle);
			return false;
		}
		Mapping = Handle;

		// A stale mapping can survive if Minecraft still has it open from a previous run. Reset
		// everything Satisfactory owns so rings start from a known state.
		auto* Header = At<proto::Header>(proto::kOffHeader);
		std::memset(Base + proto::kOffHostState, 0, sizeof(proto::HostState));
		std::memset(Base + proto::kOffOverlayCtl, 0, 0x100);
		std::memset(Base + proto::kOffInputRing, 0, proto::kInputRingDataOff);
		std::memset(Base + proto::kOffEventRing, 0, proto::kEventRingDataOff);
		std::memset(Base + proto::kOffCollisionRing, 0, 0x80);
		std::memset(Base + proto::kOffRenderRing, 0, 0x80);
		Header->version = proto::kVersion;
		Header->hostPid = ::GetCurrentProcessId();
		Header->hostHeartbeatMs = ::GetTickCount64();
		Atomic(Header->magic).store(proto::kMagic, std::memory_order_release);

		UE_LOG(LogSatisCraftory, Log, TEXT("shared memory %s (%llu MB, %s)"), proto::kMappingName, Size >> 20, bExisted ? TEXT("reused") : TEXT("created"));
		return true;
	}

	void FLink::Destroy()
	{
		if (Base) {
			::UnmapViewOfFile(Base);
			Base = nullptr;
		}
		if (Mapping) {
			::CloseHandle(static_cast<HANDLE>(Mapping));
			Mapping = nullptr;
		}
	}

	bool FLink::McAlive() const
	{
		if (!Base) {
			return false;
		}
		auto& Beat = At<proto::Header>(proto::kOffHeader)->mcHeartbeatMs;
		const uint64 Last = Atomic(Beat).load(std::memory_order_acquire);
		return Last != 0 && ::GetTickCount64() - Last < kMcTimeoutMs;
	}

	uint32 FLink::McPid() const
	{
		return Base ? Atomic(At<proto::Header>(proto::kOffHeader)->mcPid).load(std::memory_order_acquire) : 0;
	}

	void FLink::Heartbeat()
	{
		if (Base) {
			Atomic(At<proto::Header>(proto::kOffHeader)->hostHeartbeatMs).store(::GetTickCount64(), std::memory_order_release);
		}
	}

	void FLink::WriteHostState(const proto::HostState& State)
	{
		if (!Base) {
			return;
		}
		auto* Dst = At<proto::HostState>(proto::kOffHostState);
		auto Seq = Atomic(Dst->seq);
		const uint32 S = Seq.load(std::memory_order_relaxed);
		Seq.store(S + 1, std::memory_order_relaxed);
		std::atomic_thread_fence(std::memory_order_release);
		std::memcpy(reinterpret_cast<uint8*>(Dst) + 4, reinterpret_cast<const uint8*>(&State) + 4, sizeof(proto::HostState) - 4);
		Seq.store(S + 2, std::memory_order_release);
	}

	bool FLink::ReadMcState(proto::McState& Out) const
	{
		if (!Base) {
			return false;
		}
		auto* Src = At<proto::McState>(proto::kOffMcState);
		for (int Attempt = 0; Attempt < 64; ++Attempt) {
			const uint32 S1 = Atomic(Src->seq).load(std::memory_order_acquire);
			if (S1 & 1) {
				::YieldProcessor();
				continue;
			}
			std::memcpy(&Out, Src, sizeof(proto::McState));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (Atomic(Src->seq).load(std::memory_order_relaxed) == S1) {
				return S1 != 0;
			}
		}
		return false;
	}

	void FLink::PushInput(proto::InputType Type, uint16 Code, int32 A, int32 B, int32 C)
	{
		if (!Base) {
			return;
		}
		uint8* Ring = Base + proto::kOffInputRing;
		auto& Head = *reinterpret_cast<uint64*>(Ring + proto::kInputRingHeadOff);
		auto& Tail = *reinterpret_cast<uint64*>(Ring + proto::kInputRingTailOff);
		const uint64 H = Atomic(Head).load(std::memory_order_relaxed);
		const uint64 T = Atomic(Tail).load(std::memory_order_acquire);
		if (H - T >= proto::kInputRingEntries) {
			return;
		}
		auto* E = reinterpret_cast<proto::InputEvent*>(Ring + proto::kInputRingDataOff) + (H & (proto::kInputRingEntries - 1));
		E->type = Type;
		E->code = Code;
		E->a = A;
		E->b = B;
		E->c = C;
		Atomic(Head).store(H + 1, std::memory_order_release);
	}

	bool FLink::PopEvent(proto::McEvent& Out)
	{
		if (!Base) {
			return false;
		}
		uint8* Ring = Base + proto::kOffEventRing;
		auto& Head = *reinterpret_cast<uint64*>(Ring + proto::kEventRingHeadOff);
		auto& Tail = *reinterpret_cast<uint64*>(Ring + proto::kEventRingTailOff);
		const uint64 H = Atomic(Head).load(std::memory_order_acquire);
		const uint64 T = Atomic(Tail).load(std::memory_order_relaxed);
		if (T >= H) {
			return false;
		}
		Out = reinterpret_cast<const proto::McEvent*>(Ring + proto::kEventRingDataOff)[T & (proto::kEventRingEntries - 1)];
		Atomic(Tail).store(T + 1, std::memory_order_release);
		return true;
	}

	bool FLink::ReadWorldEntities(proto::WorldEntities& Out) const
	{
		if (!Base) {
			return false;
		}
		const auto* Src = At<proto::WorldEntities>(proto::kOffWorldEntities);
		for (int Attempt = 0; Attempt < 16; ++Attempt) {
			const uint32 S1 = Atomic(const_cast<uint32&>(Src->seq)).load(std::memory_order_acquire);
			if (S1 & 1) {
				::YieldProcessor();
				continue;
			}
			const uint32 Count = FMath::Min<uint32>(Src->count, proto::kMaxWorldEntities);
			std::memcpy(&Out, Src, offsetof(proto::WorldEntities, entities) + Count * sizeof(proto::WorldEntity));
			std::atomic_thread_fence(std::memory_order_acquire);
			if (Atomic(const_cast<uint32&>(Src->seq)).load(std::memory_order_relaxed) == S1) {
				Out.count = Count;
				return S1 != 0;
			}
		}
		return false;
	}

	void FLink::DrainRender(TFunctionRef<void(uint32, const uint8*, uint32)> Fn, uint64 MaxBytes)
	{
		if (!Base) {
			return;
		}
		uint8* Ring = Base + proto::kOffRenderRing;
		auto& HeadRef = *reinterpret_cast<uint64*>(Ring + proto::kRenRingHeadOff);
		auto& TailRef = *reinterpret_cast<uint64*>(Ring + proto::kRenRingTailOff);
		const uint64 Head = Atomic(HeadRef).load(std::memory_order_acquire);
		uint64 Tail = Atomic(TailRef).load(std::memory_order_relaxed);
		const uint8* Data = Ring + proto::kRenRingDataOff;
		constexpr uint64 Size = proto::kRenRingDataBytes;
		uint64 Done = 0;
		while (Tail < Head && Done < MaxBytes) {
			const uint64 Pos = Tail % Size;
			const auto* Hdr = reinterpret_cast<const proto::ColMsgHeader*>(Data + Pos);
			if (Hdr->type == proto::kRenPad) {
				Tail += Size - Pos;
				continue;
			}
			Fn(Hdr->type, Data + Pos + sizeof(proto::ColMsgHeader), Hdr->payloadBytes);
			const uint64 MsgBytes = (sizeof(proto::ColMsgHeader) + Hdr->payloadBytes + 7) & ~7ull;
			Tail += MsgBytes;
			Done += MsgBytes;
		}
		Atomic(TailRef).store(Tail, std::memory_order_release);
	}

	bool FLink::AcquireOverlayFrame()
	{
		if (!Base) {
			return false;
		}
		auto& State = At<proto::OverlayCtl>(proto::kOffOverlayCtl)->state;
		if (!(Atomic(State).load(std::memory_order_acquire) & proto::kOverlayDirty)) {
			return false;
		}
		const uint32 Old = Atomic(State).exchange(OverlayFront, std::memory_order_acq_rel);
		OverlayFront = Old & 3;
		return true;
	}

	void FLink::ResetOverlay()
	{
		if (!Base) {
			return;
		}
		Atomic(At<proto::OverlayCtl>(proto::kOffOverlayCtl)->state).store(0, std::memory_order_release);
		OverlayFront = 2;
	}

	const uint8* FLink::FrontPixels() const
	{
		return Base + proto::kOffOverlayPixels + proto::kOverlaySlotBytes * OverlayFront;
	}

	const proto::OverlaySlotHdr* FLink::FrontHeader() const
	{
		return At<proto::OverlaySlotHdr>(proto::kOffOverlaySlotHdr + sizeof(proto::OverlaySlotHdr) * OverlayFront);
	}

	bool FLink::WriteCollision(proto::ColType Type, const void* Payload, uint32 Bytes)
	{
		if (!Base) {
			return false;
		}
		uint8* Ring = Base + proto::kOffCollisionRing;
		auto& HeadRef = *reinterpret_cast<uint64*>(Ring + proto::kColRingHeadOff);
		auto& TailRef = *reinterpret_cast<uint64*>(Ring + proto::kColRingTailOff);
		uint8* Data = Ring + proto::kColRingDataOff;
		constexpr uint64 Size = proto::kColRingDataBytes;

		const uint64 MsgBytes = (sizeof(proto::ColMsgHeader) + Bytes + 7) & ~7ull;
		if (MsgBytes > Size / 2) {
			UE_LOG(LogSatisCraftory, Error, TEXT("collision message too large (%llu bytes)"), MsgBytes);
			return false;
		}
		uint64 Head = Atomic(HeadRef).load(std::memory_order_relaxed);
		const uint64 Tail = Atomic(TailRef).load(std::memory_order_acquire);
		uint64 Pos = Head % Size;
		const uint64 PadBytes = (Pos + MsgBytes > Size) ? Size - Pos : 0;
		if (Size - (Head - Tail) < MsgBytes + PadBytes) {
			return false;
		}
		if (PadBytes) {
			*reinterpret_cast<proto::ColMsgHeader*>(Data + Pos) = { proto::kColPad, 0 };
			Head += PadBytes;
			Pos = 0;
		}
		*reinterpret_cast<proto::ColMsgHeader*>(Data + Pos) = { Type, Bytes };
		std::memcpy(Data + Pos + sizeof(proto::ColMsgHeader), Payload, Bytes);
		Atomic(HeadRef).store(Head + MsgBytes, std::memory_order_release);
		return true;
	}
}
