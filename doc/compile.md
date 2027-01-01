Compiling InfoCell
==================

Dependencies
------------

Download cmake ( https://cmake.org/ )

Download python ( https://www.python.org/ )

Dependencies are handled with Conan ( https://conan.io/ )

Ususally need a pip and conan upgrade before 3rd party update
  - python.exe -m pip install --upgrade pip
  - pip install conan --upgrade

Also sometimes you need a conan profile refresh
  - conan profile detect

Project structure
-----------------

- Checkout the InfoCell repo from https://github.com/hun-nemethpeter/InfoCell

There is a copy of ARC-AGI-1 and ARC-AGI-2 datasets in this repository now, in project root folder `data`. They have different licenses although: Apache 2.0.
There is a high chance that those datasets won't change anymore and getting those datasets probably will increasingly difficult. 
Only the raw data was copied, the JavaScript based viewer is not included here, so it is still woth to clone the ARC-AGI repos for that (open file `ARC-AGI\apps\testing_interface.html` ).

Original data sources for datasets:
- Checkout the ARC-AGI repo from https://github.com/fchollet/ARC-AGI
- Checkout the ARC-AGI-2 repo from https://github.com/arcprize/ARC-AGI-2
- Download the ARC Prize 2024 dataset files from https://www.kaggle.com/competitions/arc-prize-2024/data -> Download All (optional)
- Download the ARC Prize 2025 dataset files from https://www.kaggle.com/competitions/arc-prize-2025/data -> Download All (optional)

```
ARC
  ├─ ARC-AGI
  ├─ arc-prize-2024
  └─ InfoCell
      ├─ build
      │   ├─ Debug
      │   ├─ Release
      │   └─ RelWithDebInfo
      ├─ conan
      │   ├─ Debug
      │   ├─ Release
      │   └─ RelWithDebInfo
```

The `build` and `conan` folders will be created automatically during the conan setup and the build process.

Conan Setup
-----------

Download and setup 3rd party libraries with Conan:

On Windows:

  - in "path\to\ARC\InfoCell"
  - `conan install . --settings=build_type=Debug --build=missing -of conan\Debug`
  - `conan install . --settings=build_type=Release --build=missing -of conan\Release`
  - `conan install . --settings=build_type=RelWithDebInfo --build=missing -of conan\RelWithDebInfo`

On Linux:

  - in path/to/ARC/InfoCell
  - `conan install . --settings=build_type=Release --build=missing -of conan/Debug`
  - `conan install . --settings=build_type=Release --build=missing -of conan/Release`
