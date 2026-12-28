#include "Hooks.h"
#include "xbyak/xbyak.h"
#include "skse64_common/BranchTrampoline.h"
#include "skse64_common/Relocation.h"

namespace hookedAddresses
{
	// E8 ? ? ? ? 48 8B F8 EB 02 33 FF 48 85 FF
	RelocAddr<uintptr_t>	kCachedResponseData_Ctor(MAKE_RVA(0x00000001405ED020));
	uintptr_t				kCachedResponseData_Ctor_Hook = kCachedResponseData_Ctor + 0xEC;
	uintptr_t				kCachedResponseData_Ctor_Ret = kCachedResponseData_Ctor + 0xF1;

	// E8 ? ? ? ? 8B 06 EB 09
	RelocAddr<uintptr_t>	kUIUtils_QueueDialogSubtitles(MAKE_RVA(0x000000014098E280));
	uintptr_t				kUIUtils_QueueDialogSubtitles_Hook = kUIUtils_QueueDialogSubtitles + 0x4D;
	uintptr_t				kUIUtils_QueueDialogSubtitles_Show = kUIUtils_QueueDialogSubtitles + 0x5A;
	uintptr_t				kUIUtils_QueueDialogSubtitles_Exit = kUIUtils_QueueDialogSubtitles + 0x103;

	// E8 ? ? ? ? 84 C0 75 42 48 8B 35 ? ? ? ?
	RelocAddr<uintptr_t>	kASCM_DisplayQueuedNPCChatterData(MAKE_RVA(0x0000000140984530));
	uintptr_t				kASCM_DisplayQueuedNPCChatterData_DialogSubs_Hook = kASCM_DisplayQueuedNPCChatterData + 0x1CA;
	uintptr_t				kASCM_DisplayQueuedNPCChatterData_DialogSubs_Show = kASCM_DisplayQueuedNPCChatterData + 0x1D3;
	uintptr_t				kASCM_DisplayQueuedNPCChatterData_DialogSubs_Exit = kASCM_DisplayQueuedNPCChatterData + 0x1FD;

	uintptr_t				kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Hook = kASCM_DisplayQueuedNPCChatterData + 0x99;
	uintptr_t				kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Show = kASCM_DisplayQueuedNPCChatterData + 0xA6;
	uintptr_t				kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Exit = kASCM_DisplayQueuedNPCChatterData + 0x1CA;

	// E8 ? ? ? ? F3 0F 10 35 ? ? ? ? 48 8D 4E 28
	RelocAddr<uintptr_t>	kASCM_QueueNPCChatterData(MAKE_RVA(0x0000000140983E80));
	uintptr_t				kASCM_QueueNPCChatterData_Hook = kASCM_QueueNPCChatterData + 0x85;
	uintptr_t				kASCM_QueueNPCChatterData_Show = kASCM_QueueNPCChatterData + 0x92;
	uintptr_t				kASCM_QueueNPCChatterData_Exit = kASCM_QueueNPCChatterData + 0xCA;
}

void SneakAtackVoicePath(CachedResponseData* Data, char* VoicePathBuffer)
{
	// This hook runs while Skyrim is preparing dialogue voice assets. During
	// teardown or unusual dialogue transitions, either input may be unavailable.
	if (!Data || !VoicePathBuffer)
	{
		_MESSAGE("SneakAtackVoicePath: null input; skipping voice-path processing");
		return;
	}

	_MESSAGE("Sneak attack voice path %s", VoicePathBuffer);

	// Preserve the original instruction before doing any optional processing.
	CALL_MEMBER_FN(&Data->voiceFilePath, Set)(VoicePathBuffer);

	const size_t VoicePathLength = strlen(VoicePathBuffer);
	if (VoicePathLength < 17 || VoicePathLength >= 0x104)
		return;


	std::string FUZPath(VoicePathBuffer), WAVPath(VoicePathBuffer), XWMPath(VoicePathBuffer);
	WAVPath.erase(0, 5);

	FUZPath.erase(0, 5);
	FUZPath.erase(FUZPath.length() - 3, 3);
	FUZPath.append("fuz");

	XWMPath.erase(0, 5);
	XWMPath.erase(XWMPath.length() - 3, 3);
	XWMPath.append("xwm");


	BSIStream* WAVStream = BSIStream::CreateInstance(WAVPath.c_str());
	BSIStream* FUZStream = BSIStream::CreateInstance(FUZPath.c_str());
	BSIStream* XWMStream = BSIStream::CreateInstance(XWMPath.c_str());

	// A failed stream allocation/constructor must not be dereferenced.
	if (!WAVStream || !FUZStream || !XWMStream)
	{
		_MESSAGE("Voice stream creation failed; skipping optional asset substitution");
		if (WAVStream) WAVStream->Dtor();
		if (FUZStream) FUZStream->Dtor();
		if (XWMStream) XWMStream->Dtor();
		return;
	}

//	_MESSAGE("Expected: %s", VoicePathBuffer);
//	gLog.Indent();
//	_MESSAGE("WAV Stream [%s] Validity = %d", WAVPath.c_str(), WAVStream->valid);
//	_MESSAGE("FUZ Stream [%s] Validity = %d", FUZPath.c_str(), FUZStream->valid);
//	_MESSAGE("XWM Stream [%s] Validity = %d", XWMPath.c_str(), XWMStream->valid);
//	gLog.Outdent();

//	_MESSAGE("Checking if valid:");

//	_MESSAGE("valid %d, %d, %d", WAVStream->valid, FUZStream->valid, XWMStream->valid);

	if (WAVStream->valid == 0 && FUZStream->valid == 0 && XWMStream->valid == 0)
	{
		_MESSAGE("No valid voice file, processing");
		static const int kWordsPerSecond = kWordsPerSecondSilence.GetData().i;
		static const int kMaxSeconds = 10;

		int SecondsOfSilence = 2;
		char ShimAssetFilePath[0x104] = { 0 };
		std::string ResponseText(Data->responseText.Get());

		if (ResponseText.length() > 4 && strncmp(ResponseText.c_str(), "<ID=", 4))
		{
			_MESSAGE("Got response subtitle");
			SME::StringHelpers::Tokenizer TextParser(ResponseText.c_str(), " ");
			int WordCount = 0;

			while (TextParser.NextToken(ResponseText) != -1)
				WordCount++;

			SecondsOfSilence = WordCount / ((kWordsPerSecond > 0) ? kWordsPerSecond : 2) + 1;

			if (SecondsOfSilence <= 0)
				SecondsOfSilence = 2;
			else if (SecondsOfSilence > kMaxSeconds)
				SecondsOfSilence = kMaxSeconds;

			// calculate the response text's hash and stash it for later lookups
			SubtitleHasher::Instance.Add(Data->responseText.Get());
		}

		//_MESSAGE("4");

		if (ResponseText.length() > 1 || (ResponseText.length() == 1 && ResponseText[0] == ' ' && kSkipEmptyResponses.GetData().i == 0))
		{
			_MESSAGE("Missing Asset");
			FORMAT_STR(ShimAssetFilePath, "Data\\Sound\\Voice\\Fuz Ro Doh\\Stock_%d.xwm", SecondsOfSilence);
			CALL_MEMBER_FN(&Data->voiceFilePath, Set)(ShimAssetFilePath);
			_MESSAGE("Missing Asset - Switching to '%s'", ShimAssetFilePath);
		}
	}
	//_MESSAGE("6");

	if (WAVStream) WAVStream->Dtor();
	if (FUZStream) FUZStream->Dtor();
	if (XWMStream) XWMStream->Dtor();
}

bool ShouldForceSubs(NPCChatterData* ChatterData, UInt32 ForceRegardless, const char* Subtitle)
{
	bool Result = false;

	if (Subtitle && SubtitleHasher::Instance.HasMatch(Subtitle))		// force if the subtitle is for a voiceless response
	{
		_MESSAGE("Found a match for %s - Forcing subs", Subtitle);

		Result = true;
	}
	else if (ForceRegardless || (ChatterData && ChatterData->forceSubtitles))
		Result = true;
	else
	{
		TESTopicInfo* CurrentTopicInfo = nullptr;
		PlayerDialogData* Selection = nullptr;

		// The dialogue manager can be unavailable during menu transitions or shutdown.
		// Never dereference the singleton until it has been checked.
		auto* TopicManager = override::MenuTopicManager::GetSingleton();
		if (TopicManager)
		{
			if (TopicManager->selectedResponseNode)
				Selection = TopicManager->selectedResponseNode->Head.Data;
			else
				Selection = TopicManager->lastSelectedResponse;

			if (Selection)
				CurrentTopicInfo = Selection->parentTopicInfo;
			else if (TopicManager->rootTopicInfo)
				CurrentTopicInfo = TopicManager->rootTopicInfo;
			else
				CurrentTopicInfo = TopicManager->unk14;
		}

		if (CurrentTopicInfo)
		{
			if ((CurrentTopicInfo->dialogFlags >> 9) & 1)		// force subs flag's set
				Result = true;
		}
	}

	return Result;
}

bool ShouldForceSubs1(NPCChatterData* ChatterData, UInt32 ForceRegardless, const char* Subtitle)
{
	_MESSAGE("ShouldForceSubs1");
	return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
}
bool ShouldForceSubs2(NPCChatterData* ChatterData, UInt32 ForceRegardless, const char* Subtitle)
{
	_MESSAGE("ShouldForceSubs2");
	return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
}
bool ShouldForceSubs3(NPCChatterData* ChatterData, UInt32 ForceRegardless, const char* Subtitle)
{
	_MESSAGE("ShouldForceSubs3");
	if (!ChatterData || !g_invalidRefHandle)
		return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);

	if (ChatterData->speaker != (*g_invalidRefHandle) && ChatterData->speaker != 0) {
		NiPointer<TESObjectREFR> refr;
		LookupREFRByHandle(ChatterData->speaker, refr);

		/*
		if (!refr || !refr->baseForm)
			return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
		TESNPC* npc = DYNAMIC_CAST(refr->baseForm, TESForm, TESNPC);
		if (npc) {
			const char* nName(npc->fullName.GetName());
			const char* nRace(npc->race.race->fullName.GetName());

			_MESSAGE("Checking for custom XML NPC voice %s, %s", nName, nRace);

			FuzRoBorkNamespace::NPCObj npc;
			if (FuzRoBorkNamespace::GetNPC(string(nName), string(nRace), &npc)) {
				_MESSAGE("Overriding subs because custom XML NPC voice %s, %s", nName, nRace);
				FuzRoBorkNamespace::startNPCSpeech(Subtitle, refr);
				return true;

			}
		}
		*/
		if (Subtitle && SubtitleHasher::Instance.HasMatch(Subtitle))		// force if the subtitle is for a voiceless response
		{
			_MESSAGE("Voiceless NPC speech %s", Subtitle);
			
			if (!refr || !refr->baseForm) {
				_MESSAGE("Couldn't get speaker; falling back to normal subtitle handling");
				return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
			}

			TESNPC* npc = DYNAMIC_CAST(refr->baseForm, TESForm, TESNPC);
			if (!npc) {
				_MESSAGE("Speaker base form is not an NPC; falling back to normal subtitle handling");
				return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
			}

			_MESSAGE("Speaker: %s (%s)", npc->fullName.GetName(), CALL_MEMBER_FN(npc, GetSex)() == 0 ? "male" : "female");

			FuzRoBorkNamespace::AddSpeechToQueue(npc, Subtitle);

			return true;
		}
	}
	return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
}
bool ShouldForceSubs4(NPCChatterData* ChatterData, UInt32 ForceRegardless, const char* Subtitle)
{
	_MESSAGE("ShouldForceSubs4");
	return ShouldForceSubs(ChatterData, ForceRegardless, Subtitle);
}

#define PUSH_VOLATILE		push(rcx); push(rdx); push(r8); sub(rsp, 0x20);
#define POP_VOLATILE		add(rsp, 0x20); pop(r8); pop(rdx); pop(rcx); 

bool InstallHooks()
{
	if (!g_branchTrampoline.Create(1024 * 1))
	{
		_ERROR("Couldn't create branch trampoline. this is fatal. skipping remainder of init process.");
		return false;
	}

	if (!g_localTrampoline.Create(1024 * 1, nullptr))
	{
		_ERROR("Couldn't create codegen buffer. this is fatal. skipping remainder of init process.");
		return false;
	}

	{
		struct HotswapReponseAssetPath_Code : Xbyak::CodeGenerator
		{
			HotswapReponseAssetPath_Code(void* buf) : Xbyak::CodeGenerator(4096, buf)
			{
				Xbyak::Label RetnLabel;

				push(rcx);
				push(rdx);		// asset path
				// Reserve the mandatory 32-byte Windows x64 shadow space before
				// calling the C++ hook. Without it, the callee may overwrite the
				// caller's stack frame and corrupt subsequent stream arguments.
				sub(rsp, 0x20);
				mov(rcx, rbx);	// cached response
				mov(rax, (uintptr_t)SneakAtackVoicePath);
				call(rax);
				add(rsp, 0x20);
				pop(rdx);
				pop(rcx);
				jmp(ptr[rip + RetnLabel]);

				L(RetnLabel);
				dq(hookedAddresses::kCachedResponseData_Ctor_Ret);
			}
		};

		void* CodeBuf = g_localTrampoline.StartAlloc();
		HotswapReponseAssetPath_Code Code(CodeBuf);
		g_localTrampoline.EndAlloc(Code.getCurr());

		g_branchTrampoline.Write5Branch(hookedAddresses::kCachedResponseData_Ctor_Hook, uintptr_t(Code.getCode()));
	}

	{
		struct UIUtilsQueueDialogSubs_Code : Xbyak::CodeGenerator
		{
			UIUtilsQueueDialogSubs_Code(void* buf) : Xbyak::CodeGenerator(4096, buf)
			{
				Xbyak::Label ShowLabel;

				mov(rax, (uintptr_t)CanShowDialogSubtitles);
				PUSH_VOLATILE;
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				PUSH_VOLATILE;
				xor (rcx, rcx);
				xor (rdx, rdx);
				mov(r8, r14);	// subtitle
				mov(rax, (uintptr_t)ShouldForceSubs1);
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				jmp(ptr[rip]);
				dq(hookedAddresses::kUIUtils_QueueDialogSubtitles_Exit);

				L(ShowLabel);
				jmp(ptr[rip]);
				dq(hookedAddresses::kUIUtils_QueueDialogSubtitles_Show);
			}
		};

		void* CodeBuf = g_localTrampoline.StartAlloc();
		UIUtilsQueueDialogSubs_Code Code(CodeBuf);
		g_localTrampoline.EndAlloc(Code.getCurr());

		g_branchTrampoline.Write5Branch(hookedAddresses::kUIUtils_QueueDialogSubtitles_Hook, uintptr_t(Code.getCode()));
	}

	{
		struct ASCMDisplayQueuedNPCChatterData_DialogSubs_Code : Xbyak::CodeGenerator
		{
			ASCMDisplayQueuedNPCChatterData_DialogSubs_Code(void* buf) : Xbyak::CodeGenerator(4096, buf)
			{
				Xbyak::Label ShowLabel;

				mov(rax, (uintptr_t)CanShowDialogSubtitles);
				PUSH_VOLATILE;
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				PUSH_VOLATILE;
				mov(rcx, rsi);
				xor (rdx, rdx);
				mov(r8, ptr[rsi + 0x8]);	// subtitle
				mov(rax, (uintptr_t)ShouldForceSubs2);
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_DialogSubs_Exit);

				L(ShowLabel);
				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_DialogSubs_Show);
			}
		};

		void* CodeBuf = g_localTrampoline.StartAlloc();
		ASCMDisplayQueuedNPCChatterData_DialogSubs_Code Code(CodeBuf);
		g_localTrampoline.EndAlloc(Code.getCurr());

		g_branchTrampoline.Write5Branch(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_DialogSubs_Hook, uintptr_t(Code.getCode()));
	}

	{
		struct ASCMDisplayQueuedNPCChatterData_GeneralSubs_Code : Xbyak::CodeGenerator
		{
			ASCMDisplayQueuedNPCChatterData_GeneralSubs_Code(void* buf) : Xbyak::CodeGenerator(4096, buf)
			{
				Xbyak::Label ShowLabel;

				mov(rax, (uintptr_t)CanShowGeneralSubtitles);
				PUSH_VOLATILE;
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				PUSH_VOLATILE;
				mov(rcx, rsi);
				xor (rdx, rdx);
				mov(r8, ptr[rsi + 0x8]);	// subtitle
				mov(rax, (uintptr_t)ShouldForceSubs3);
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Exit);

				L(ShowLabel);
				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Show);
			}
		};

		void* CodeBuf = g_localTrampoline.StartAlloc();
		ASCMDisplayQueuedNPCChatterData_GeneralSubs_Code Code(CodeBuf);
		g_localTrampoline.EndAlloc(Code.getCurr());

		g_branchTrampoline.Write5Branch(hookedAddresses::kASCM_DisplayQueuedNPCChatterData_GeneralSubs_Hook, uintptr_t(Code.getCode()));
	}

	{
		struct ASCMQueueNPCChatterData_Code : Xbyak::CodeGenerator
		{
			ASCMQueueNPCChatterData_Code(void* buf) : Xbyak::CodeGenerator(4096, buf)
			{
				Xbyak::Label ShowLabel;

				mov(rax, (uintptr_t)CanShowDialogSubtitles);
				PUSH_VOLATILE;
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				PUSH_VOLATILE;
				xor (rcx, rcx);
				mov(rdx, r15d);
				mov(r8, rbp);	// subtitle
				mov(rax, (uintptr_t)ShouldForceSubs4);
				call(rax);
				POP_VOLATILE;
				test(al, al);
				jnz(ShowLabel);

				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_QueueNPCChatterData_Exit);

				L(ShowLabel);
				jmp(ptr[rip]);
				dq(hookedAddresses::kASCM_QueueNPCChatterData_Show);
			}
		};

		void* CodeBuf = g_localTrampoline.StartAlloc();
		ASCMQueueNPCChatterData_Code Code(CodeBuf);
		g_localTrampoline.EndAlloc(Code.getCurr());

		g_branchTrampoline.Write5Branch(hookedAddresses::kASCM_QueueNPCChatterData_Hook, uintptr_t(Code.getCode()));
	}

	return true;
}