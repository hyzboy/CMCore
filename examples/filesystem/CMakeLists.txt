cm_example_project("FileSystem" FixFilenameTest    FixFilenameTest.cpp)
cm_example_project("FileSystem" NormalizeFilenameTest NormalizeFilenameTest.cpp)
cm_example_project("FileSystem" EnumFileTest       EnumFileTest.cpp)
cm_example_project("FileSystem" FileMoveTest       FileMoveTest.cpp)

if(BUILD_TESTING)
    add_test(NAME NormalizeFilenameTest COMMAND $<TARGET_FILE:NormalizeFilenameTest>)
    add_test(NAME FileMoveTest COMMAND $<TARGET_FILE:FileMoveTest>)
    set_tests_properties(FileMoveTest PROPERTIES TIMEOUT 30)
endif()

IF(WIN32)
cm_example_project("FileSystem" EnumVolumeTest     EnumVolumeTest.cpp)
ENDIF(WIN32)
