--!strict
-- Node 0 of Space Station Hectare 2 (552000022): Burke covers the security screens, then Hectare 2
local tutorial = require("lib/jett_tutorial")

local burke = tutorial.npc.burke
user:forcedInput("none")
tutorial.talk(user, {
	tutorial.by(burke, "You got the Master Key? Good work. Now listen, every screen on this station is watching that hallway."),
	tutorial.by(burke, "I'll cover the screens from the control room. While they're blind, you run for the vault at the far end and grab the core."),
	tutorial.me("Got it. Just don't let them see me coming, Burke."),
	tutorial.by(burke, "Trust me, partner. Nobody will see a thing."),
})
tutorial.moveOn(user, tutorial.field.hectare2)
