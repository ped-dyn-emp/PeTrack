target_sources(petrack_tests PRIVATE
    tst_io.cpp
    tst_SkeletonTree.cpp
    tst_exportTxt.cpp
    tst_exportHdf5.cpp
    tst_exportTrc.cpp
    tst_exportTxtApproval.cpp
)

# directory holding the approved txt files (and where received files are written on mismatch)
target_compile_definitions(petrack_tests PRIVATE TXT_APPROVAL_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data/txt_approval")
