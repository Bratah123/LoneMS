--!strict
-- Dimensional Mirror (9010022). No WZ file holds its destination list

if require("lib/shade_advancement").dimensionalMirror(npc, user) then
	return
end
npc:sayOk("The #bDimensional Mirror#k shows nothing yet.\r\n\r\nNo destinations are available for now.")
