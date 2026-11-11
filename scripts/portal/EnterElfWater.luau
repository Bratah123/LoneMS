if require("lib/mercedes").isMercedes(user) and user:quest(24077).state == 1 then
    user:createInstance("mercedes_occupied", 910150230)
end
user:warp(101050020)
