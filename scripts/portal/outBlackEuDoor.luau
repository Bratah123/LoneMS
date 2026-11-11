if user:quest(24072).state == 1 then
    if user.field:mobCount(9300429) > 0 then
        user:message("Defeat the Black Wing henchmen before entering Elluel.")
        return
    end
    user:quest(24072):setRecord("1")
end
user:warp(101050000, "west00")
