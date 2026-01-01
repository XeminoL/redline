# Redline

<img src="art/marking.png" alt="Typing a short expansion: the third line gets a red line, and the red line goes away once the step is fixed" width="780">

A notebook for algebra. You write your working one step per line, and Redline puts a red line under the first step that is no longer equal to the one before it, along with a number where the two lines give different answers.

It runs in the browser at https://xeminol.github.io/redline/ and nothing you type leaves the page.

<img src="art/numbers.svg" alt="The same made-up numbers go into three lines; the first two always agree, the third gives different answers and is circled in red" width="620">

Building it yourself takes CMake, Ninja and a C++20 compiler, plus Emscripten for the web page:

```
cmake --preset native && cmake --build --preset native
cmake --preset web && cmake --build --preset web
```