if user:quest(24101).state == 1 then
    npc:sayNext("A cheerful melody fills Elluel. Moonie smiles as he remembers playing with his friends.")
    require("lib/mercedes").mark(user, 24103)
else
    require("lib/mercedes_tutorial").music(npc, user, user:quest(24003))
end
