--!strict
-- Edelstein Park 2 (310020100), portal enter_mastema: the Strange Monster (23210), then Mastema at the fountain
local demon = require("lib/demon")

local fountainPortal = "enter"

if not demon.isSlayer(user) then
	user:message("Only the sound of the fountain can be heard.")
	return
end
local beast = user:quest(demon.quest.strangeBeast)
if beast.state == demon.kNotStarted then
	user:message("Only the sound of the fountain can be heard.")
	return
end
if beast.state == demon.kStarted and not beast:canComplete() then
	user:createInstance(demon.event.strangeBeast, demon.field.fountain1)
end
demon.ensureTwinRecord(user)
user:warp(demon.field.fountain2, fountainPortal)
