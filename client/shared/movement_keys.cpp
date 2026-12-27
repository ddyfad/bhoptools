#include "movement_keys.h"
#include "settings.h"
#include "utils.h"
#include "sigs.h"
#include "game_layout.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace movement_keys {
namespace {

using Callback = void (*)(const CCommandX&);
struct Hook {
	const char* name;
	Callback handler;
	ConCommandX* command = nullptr;
	Callback original = nullptr;
};

State state;
void Send(int d, bool down, int key);

template<int D, bool Down>
void Move(const CCommandX& c);

void Jump(const CCommandX& c);
Hook hooks[] = {
	{ "+forward", Move<Forward, true> }, { "-forward", Move<Forward, false> },
	{ "+back", Move<Back, true> }, { "-back", Move<Back, false> },
	{ "+moveleft", Move<Left, true> }, { "-moveleft", Move<Left, false> },
	{ "+moveright", Move<Right, true> }, { "-moveright", Move<Right, false> },
	{ "+jump", Jump },
};

template<int D, bool Down>
void Move(const CCommandX& c)
{
	const int key = c.argc > 1 && c.argv[1] ? atoi(c.argv[1]) : 0;
	state.Move(D, Down, key, settings::Get().nulls, [&](int d, bool down, int id) {
		// Preserve the engine's original command verbatim for ordinary inputs.
		if (d == D && down == Down && id == key) hooks[D * 2 + !Down].original(c);
		else Send(d, down, id);
	});
}

void Jump(const CCommandX& c)
{
	const Settings& s = settings::Get();
	if (s.wrelease) state.Jump(s.nulls, Send);
	hooks[Count * 2].original(c);
}

void Send(int d, bool down, int key)
{
	const Hook& hook = hooks[d * 2 + !down];
	CCommandX cmd = {};
	char number[16];
	cmd.argc = 1;
	cmd.argv[0] = hook.name;
	if (key && key != -1) {
		snprintf(number, sizeof(number), "%d", key);
		cmd.argv[1] = number;
		cmd.argc = 2;
	}
	hook.original(cmd);
}

}

bool Install()
{
	if (hooks[0].original) return true;
	void* cvar = CreateInterfaceIn(VSTDLIB_MODULE, "VEngineCvar004");
	if (!cvar) return false;
	// Validate every callback before replacing any of them.
	for (Hook& h : hooks) {
		auto* cmd = VFunc<ConCommandX* (*)(void*, const char*)>(cvar, VT_Cvar_FindBase)(cvar, h.name);
		if (!cmd) return false;
		if (!VFunc<bool (*)(void*)>(cmd, VT_CCB_IsCommand)(cmd) || !cmd->name || strcmp(cmd->name, h.name)
				|| (cmd->bits & 6) != 2 || !cmd->callback || !InModuleCode(CLIENT_MODULE, cmd->callback)) {
			CoreLog("movement keys: incompatible %s callback, nulls and W release unavailable", h.name);
			return true;
		}
		h.command = cmd;
	}
	for (Hook& h : hooks) {
		h.original = reinterpret_cast<Callback>(h.command->callback);
		h.command->callback = reinterpret_cast<void*>(h.handler);
	}
	return true;
}

void SettingsChanged()
{
	for (int axis = 0; axis < 2; ++axis) state.Sync(axis, settings::Get().nulls, Send);
}

void Reset()
{
	state = State{};
}

void Uninstall()
{
	for (Hook& h : hooks) {
		if (h.original && h.command->callback == reinterpret_cast<void*>(h.handler))
			h.command->callback = reinterpret_cast<void*>(h.original);
		h.original = nullptr;
		h.command = nullptr;
	}
	Reset();
}

}
