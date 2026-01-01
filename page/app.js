const STORAGE_KEY = "redline-working";
const PAUSE_MS = 120;
const TRIES = {
  expand: "(x + 1)^2\n= x^2 + 2x + 1\n= x^2 + 1",
  solve: "3(x - 1) = 2(x + 1)\n3x - 3 = 2x + 2\n3x - 2x = 2 - 3\nx = -1",
  trig: "sin(2x) + cos(2x)\n= 2sin x cos x + cos^2 x - sin^2 x\n= 2sin x cos x + 1 - 2sin^2 x",
  clear: "",
};
const FIRST_VISIT = `${TRIES.expand}\n\n${TRIES.solve}`;

const steps = document.getElementById("steps");
const page = document.getElementById("page");
let checker = null;
let timer = 0;

function rowFor(entry) {
  const row = document.createElement("div");
  row.className = `row ${entry.s}`;
  if (entry.s === "gap") {
    return row;
  }
  const ink = document.createElement("span");
  ink.className = "ink";
  ink.innerHTML = entry.h;
  row.append(ink);
  if (entry.n) {
    const note = document.createElement("span");
    note.className = "note";
    note.textContent = entry.n;
    row.append(note);
  }
  return row;
}

function mark() {
  const text = steps.value;
  localStorage.setItem(STORAGE_KEY, text);
  if (!checker) {
    return;
  }
  const rows = JSON.parse(checker(text));
  const empty = rows.every((entry) => entry.s === "gap");
  page.replaceChildren(...(empty ? [] : rows.map(rowFor)));
}

function soon() {
  clearTimeout(timer);
  timer = setTimeout(mark, PAUSE_MS);
}

steps.value = localStorage.getItem(STORAGE_KEY) ?? FIRST_VISIT;
steps.addEventListener("input", soon);

for (const button of document.querySelectorAll("[data-try]")) {
  button.addEventListener("click", () => {
    steps.value = TRIES[button.dataset.try];
    steps.focus();
    mark();
  });
}

Redline().then((module) => {
  checker = (text) => module.ccall("check", "string", ["string"], [text]);
  mark();
});