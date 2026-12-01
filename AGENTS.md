# Project overview

## Purpose

The FINVOICE3-CPP library is a C++ library for generating e-invoices in Finvoice 3.0 format.

## Technology Stack

- C++ as the programming language
- CMake as the build system
- Catch2 as the testing tool

## Project structure

A standard CMake project (also usable from Qt Creator):

finvoice3-cpp/
│
├── lib/ # library source
│ ├── (source files)
│ └── CMakeLists.txt # library target
│
├── test/ # test application
│ ├── main.cpp
│ ├── (other test files)
│ └── CMakeLists.txt # test target and CTest registration
│
└── CMakeLists.txt # root project

## Finvoice 3.0 schema file

To understand Finvoice 3.0 structure, read the schema file at lib/Finvoice3.0.xsd.

## Architectural Principles

- A static library
- CMake subdirectory project
- A "raw" API – the libary provides access point to various Finvoice elements, but does not validate or control how the user modifies the document or its structure

## Development Guidelines

- Follow established coding style
- After each successfull step, do not commit your code unless explicitly asked to
- When facing a problem, stop and ask for instructions
- If Git or other versions control tools are used, stay in your designated branch – do not create new branches unless explicitly asked to
- Use the schema file described above to make sure your code changes are valid
- Read README.md for additional information
