if user.field:mobCount(9300433) > 0 then
    user:message("Defeat the Black Wing henchmen before leaving.")
    return
end
if user:quest(24084).state == 1 then
    user:quest(24084):setRecord("1")
    if not user:quest(24084):complete() then
        user:message("Make room for your quest rewards before leaving.")
        return
    end
end
user:warp(105000000)
