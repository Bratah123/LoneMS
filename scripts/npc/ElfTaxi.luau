local destination = user.fieldId == 101000000 and 101050000 or 101000000
if npc:askYesNo(`Travel to #m{destination}#?`) then user:warp(destination) end
