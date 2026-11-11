--!strict
local rooms = { [100000201] = 100000205, [103000003] = 103000008, [102000003] = 102000004, [101000003] = 101000004, [101000010] = 101000004, [101000011] = 101000004, [910142040] = 101000004 }
local target = rooms[user.fieldId]
if target ~= nil then user:warp(target) end
