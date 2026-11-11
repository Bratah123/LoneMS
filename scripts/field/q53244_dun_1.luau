--!strict
-- Node 0 of the Black Barrier Cave (552000070): the user spots the client, then walks on to node 1
local direction = require("lib/direction")
local jett = require("lib/jett")

if not jett.isStarted(user, jett.quest.rendezvous) then
	direction.finish(user)
	return
end
user:forcedInput("none")
direction.talk(user, {
	{ player = true, text = "(This must be the place Han described. Someone is waiting at the end of the cave...)" },
})
user:forcedInput("left")
