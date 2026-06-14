# Building Melon

```bash 
cmake -S . -B build
cmake --build build/
```

To test:

```bash 
ctest --test-dir build/ --output-on-failure
```

## Bootstrapping

Current version of melon can bootstrap the build itself. Note that you will need the previous compiled melon binary to run

Assuming you have it built:

```bash 
./build/melon --backend cmake CMake-bootstrap.melon -o CMakeLists.txt

cmake --build build/
```
