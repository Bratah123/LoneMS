--!strict
-- Elluel (101050000), portal west00

if require("lib/mercedes").isMercedes(user) and user:quest(24040).state == 1 then
    require("lib/mercedes").mark(user, 24093)
end
user:warp(101050100, "east00")
