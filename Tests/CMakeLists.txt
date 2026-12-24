set(NANO_TEST_GROUP_BY PREFIX)

foreach (module Core Kit Audio Music Physics Camera Game Anim World Stones Flora Character Render)
    litho_add_tests(${module})
endforeach ()
