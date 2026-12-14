#pragma once

#include "CoreMinimal.h"

// Optional link to the Everthaw Java server. OFFLINE STUB, by design.
//
// This first playable slice is a complete offline game. Nothing in this
// class opens a socket, and the module does not even depend on the Sockets
// or Networking modules, so networking cannot break the first compile or
// stall the title screen when no server is running.
//
// Protocol the Java server speaks, for whoever wires this up next:
//   Transport : TCP, port 7777 (see Config/DefaultGame.ini notes and the
//               Java server folder shipped beside this project)
//   Framing   : newline-delimited JSON, one object per line, UTF-8
//   Requests  : {"op":"hello"} | {"op":"register",...} | {"op":"login",...}
//               {"op":"create_character",...} | {"op":"list_characters"}
//               {"op":"chat",...} | {"op":"ping"}
//   Replies   : one JSON object per line; treat unknown ops as ignorable.
//
// Suggested next step (not done here): add "Sockets" and "Networking" to
// Everthaw.Build.cs, connect on a background thread with FSocket, queue
// parsed lines back to the game thread, and keep every failure path
// falling back to the offline character in UEverthawSaveGame.
class FEverthawServerLink
{
public:
	static constexpr int32 DefaultPort = 7777;

	// Always false in this build. The HUD uses it only to label the session
	// "Offline" so the seam is visible in game.
	bool IsConnected() const { return false; }

	FString DescribeSession() const
	{
		return TEXT("Offline (Java server link not connected)");
	}
};
