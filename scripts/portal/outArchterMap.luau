--!strict
-- Bowman Instructional School (100000201), portal out02

if require("lib/mercedes").isMercedes(user) and user:quest(24071).state == 1 and not require("lib/mercedes").marked(user, 24095) then
    user:createInstance("mercedes_assailant", 100000000)
end
user:warp(100000000, "Achter00")
