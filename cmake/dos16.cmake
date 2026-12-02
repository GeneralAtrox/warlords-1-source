set(CMAKE_SYSTEM_NAME DOS)
set(CMAKE_SYSTEM_PROCESSOR I86)
set(CMAKE_C_COMPILER wcl)
# The large model gives the recovered code 16-bit ints and far data and code pointers.
set(CMAKE_C_FLAGS_INIT "-ml -za99")
