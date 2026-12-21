ADD_SUBDIRECTORY (python)

ADD_CUSTOM_TARGET (doc)
if (ENABLE_PYTHON)
    ADD_DEPENDENCIES (doc doc-python)
endif (ENABLE_PYTHON)

option(BUILD_DOC_C "Build C API documentation" ON)
if(BUILD_DOC_C)
    find_package(Doxygen REQUIRED)
    CONFIGURE_FILE("Doxyfile.in.in" "${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.in" @ONLY)
    add_custom_target(doc-c
        ${DOXYGEN_EXECUTABLE} ${CMAKE_CURRENT_BINARY_DIR}/Doxyfile.in
        COMMENT "Building C API documentation with Doxygen" VERBATIM)
    ADD_DEPENDENCIES (doc doc-c)
endif(BUILD_DOC_C)

IF(ENABLE_DRPM)
    SET(ENABLE_DRPM_MAN 1)
ELSE()
    SET(ENABLE_DRPM_MAN 0)
ENDIF()
IF(WITH_LIBMODULEMD)
    SET(WITH_LIBMODULEMD_MAN 1)
ELSE()
    SET(WITH_LIBMODULEMD_MAN 0)
ENDIF()
IF(WITH_ZCHUNK)
    SET(WITH_ZCHUNK_MAN 1)
ELSE()
    SET(WITH_ZCHUNK_MAN 0)
ENDIF()
CONFIGURE_FILE(createrepo_c.8.in ${CMAKE_CURRENT_BINARY_DIR}/createrepo_c.8 @ONLY)
CONFIGURE_FILE(mergerepo_c.8.in ${CMAKE_CURRENT_BINARY_DIR}/mergerepo_c.8 @ONLY)
CONFIGURE_FILE(modifyrepo_c.8.in ${CMAKE_CURRENT_BINARY_DIR}/modifyrepo_c.8 @ONLY)

IF(CREATEREPO_C_INSTALL_MANPAGES)
    INSTALL(FILES ${CMAKE_CURRENT_BINARY_DIR}/createrepo_c.8
                  ${CMAKE_CURRENT_BINARY_DIR}/mergerepo_c.8
                  ${CMAKE_CURRENT_BINARY_DIR}/modifyrepo_c.8
                  sqliterepo_c.8
            DESTINATION "${CMAKE_INSTALL_MANDIR}/man8"
            COMPONENT bin)
ENDIF(CREATEREPO_C_INSTALL_MANPAGES)
