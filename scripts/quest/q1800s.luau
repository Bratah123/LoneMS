--!strict
if npc:askAccept("The Resistance needs your help. Meet me in the Secret Plaza?") and quest:start() then
	user:warp(310010000)
end
