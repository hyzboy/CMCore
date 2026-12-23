cm_example_project("System" GetCpuInfo GetCpuInfo.cpp)

cm_example_project("System" ArchTest ArchTest.cpp)

cm_example_project("System" LoggerTest LoggerTest.cpp)
cm_example_project("System" MemoryMigrationTest MemoryMigrationTest.cpp)

if(BUILD_TESTING)
    add_test(NAME MemoryMigrationTest COMMAND $<TARGET_FILE:MemoryMigrationTest>)
    set_tests_properties(MemoryMigrationTest PROPERTIES TIMEOUT 30)
endif()
