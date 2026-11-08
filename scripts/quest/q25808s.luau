--!strict
-- Where You Came From (25808), start script, from the quest window: the Kaiser's Temple of Time memory
local kaiser = require("lib/kaiser")
local maple = require("lib/kaiser_maple")
local templeOfTime = require("lib/temple_of_time")

npc:sayNext("#bThe Memory Keeper said I must return to where everything first started. When I first awakened as a Kaiser? Or when I first arranged Heliseum Force with Tear and Velderoth?#k", { playerSpeaks = true })
npc:sayNextPrev("#bNo... It was the training with Tear and Velderoth. We were young, but we fought for what we loved. That was my beginning.#k", { playerSpeaks = true })
if quest.state == kaiser.kNotStarted and not quest:start() then
	return
end
if quest.state == kaiser.kStarted and not quest:complete() then
	return
end
templeOfTime.restoreMemory(user)
npc:sayOk(`#b(Tear... Velderoth... You miss those days. Your memories are back: return to the #p{maple.npc.memoryKeeper}#.)#k`, { playerSpeaks = true })
