set(NANO_TEST_GROUP_BY PREFIX)

foreach (module Core Kit Audio Music Physics Camera Game Touch Anim World Stones Flora Character Render)
    litho_add_tests(${module})
endforeach ()
