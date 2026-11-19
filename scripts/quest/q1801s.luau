--!strict
if npc:askAccept("We found Orchid in Gelimer's laboratory. Let me show you what happened.") and quest:start() then
	user:warp(957020001)
end
