set(COMPONENTS_READ_BUFFER_SIZE "8192" CACHE STRING "Components-Filework: Size of a buffer to read in every read operation")

COMPONENTS_CONFIGURE_COMPONENT(Filework "1.0.0")
target_compile_definitions(Components-Filework PRIVATE COMPONENTS_READ_BUFFER_SIZE=${COMPONENTS_READ_BUFFER_SIZE})

COMPONENTS_LINK_COMPONENT(Components-Filework ExtraClasses)
COMPONENTS_LINK_COMPONENT(Components-Filework Logger)
COMPONENTS_ADD_COMPONENT_TEST(Filework)
