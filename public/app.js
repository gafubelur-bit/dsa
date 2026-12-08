(function () {
  "use strict";

  const exprInput = document.getElementById("exprInput");
  const btnEvaluate = document.getElementById("btnEvaluate");
  const btnStepMode = document.getElementById("btnStepMode");
  const btnKeyEval = document.getElementById("btnKeyEval");
  const btnClear = document.getElementById("btnClear");
  const btnBackspace = document.getElementById("btnBackspace");
  const exampleSelect = document.getElementById("exampleSelect");
  const engineStatus = document.getElementById("engineStatus");

  const resultValue = document.getElementById("resultValue");
  const errorBanner = document.getElementById("errorBanner");

  const btnReset = document.getElementById("btnReset");
  const btnPrev = document.getElementById("btnPrev");
  const btnPlayPause = document.getElementById("btnPlayPause");
  const btnNext = document.getElementById("btnNext");
  const btnEnd = document.getElementById("btnEnd");
  const speedRange = document.getElementById("speedRange");
  const stepCounter = document.getElementById("stepCounter");

  const stepActionBadge = document.getElementById("stepActionBadge");
  const stepDescText = document.getElementById("stepDescText");
  const phasePills = document.querySelectorAll(".phase-pill");

  const infixTokensContainer = document.getElementById("infixTokensContainer");
  const postfixQueueContainer = document.getElementById("postfixQueueContainer");
  const tokenCountBadge = document.getElementById("tokenCountBadge");

  const opStackWell = document.getElementById("opStackWell");
  const valStackWell = document.getElementById("valStackWell");
  const opStackMeta = document.getElementById("opStackMeta");
  const valStackMeta = document.getElementById("valStackMeta");

  const treeSvg = document.getElementById("treeSvg");
  const traversalOutput = document.getElementById("traversalOutput");
  const traceLogList = document.getElementById("traceLogList");

  const sbTokens = document.getElementById("sbTokens");
  const sbSteps = document.getElementById("sbSteps");
  const sbTime = document.getElementById("sbTime");

  let engineData = null;
  let currentStepIdx = -1;
  let playTimer = null;
  let travTimer = null;

  /* -------------------------------------------------------------------------
   * 1. Backend Health Check
   * ------------------------------------------------------------------------- */
  async function checkEngineHealth() {
    try {
      const res = await fetch("/api/health");
      if (!res.ok) throw new Error("HTTP " + res.status);
      const data = await res.json();
      engineStatus.className = "status-pill status-ok";
      engineStatus.querySelector(".status-label").textContent = "Connected: " + (data.engine || "C11 Engine");
    } catch (_err) {
      engineStatus.className = "status-pill status-err";
      engineStatus.querySelector(".status-label").textContent = "C Engine Offline";
    }
  }

  /* -------------------------------------------------------------------------
   * 2. Evaluate via C11 Backend API
   * ------------------------------------------------------------------------- */
  async function runEvaluation(stepMode) {
    stopPlayback();
    stopTraversalAnim();

    const expression = exprInput.value.trim();
    if (!expression) {
      showError("Please enter a mathematical expression.");
      return;
    }

    try {
      const res = await fetch("/api/evaluate", {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ expression })
      });
      const data = await res.json();
      engineData = data;

      sbTime.textContent = "C Exec Time: " + (data.elapsed_us != null ? data.elapsed_us.toFixed(1) + " µs" : "—");
      sbTokens.textContent = "Tokens: " + (data.infix_tokens ? data.infix_tokens.length : 0);
      sbSteps.textContent = "Trace Steps: " + (data.trace ? data.trace.length : 0);

      if (!data.ok) {
        showError(data.error || "Evaluation failed.");
        resultValue.textContent = "ERR";
        resultValue.style.color = "var(--accent-red)";
      } else {
        hideError();
        resultValue.textContent = formatNumber(data.result);
        resultValue.style.color = "var(--accent-green)";
      }

      renderInfixTokens(data.infix_tokens || []);
      renderTraceLog(data.trace || []);
      renderExpressionTree(data.tree);

      const total = data.trace ? data.trace.length : 0;
      if (total > 0) {
        if (stepMode) {
          goToStep(0);
          startPlayback();
        } else {
          goToStep(total - 1);
        }
      } else {
        currentStepIdx = -1;
        updateStepUI();
      }
    } catch (err) {
      showError("Failed to reach C11 backend server. Ensure the C server is running.");
    }
  }

  function showError(msg) {
    errorBanner.textContent = msg;
    errorBanner.classList.remove("hidden");
  }

  function hideError() {
    errorBanner.textContent = "";
    errorBanner.classList.add("hidden");
  }

  function formatNumber(n) {
    if (n === null || n === undefined || Number.isNaN(n)) return "NaN";
    return Number(n.toPrecision(12)).toString();
  }

  /* -------------------------------------------------------------------------
   * 3. Token & Trace Rendering
   * ------------------------------------------------------------------------- */
  function renderInfixTokens(tokens) {
    infixTokensContainer.innerHTML = "";
    tokenCountBadge.textContent = tokens.length + " tokens";
    tokens.forEach((tok, idx) => {
      const chip = document.createElement("span");
      chip.className = "tok-chip tok-" + tok.type;
      chip.textContent = tok.lexeme;
      chip.dataset.idx = String(idx);
      chip.title = tok.type + (tok.type === "NUMBER" ? " (" + tok.value + ")" : "");
      infixTokensContainer.appendChild(chip);
    });
  }

  function renderPostfixQueue(queueItems) {
    postfixQueueContainer.innerHTML = "";
    queueItems.forEach((lex) => {
      const chip = document.createElement("span");
      chip.className = "tok-chip";
      chip.textContent = lex;
      postfixQueueContainer.appendChild(chip);
    });
  }

  function renderStack(wellEl, metaEl, items, isNumeric) {
    wellEl.innerHTML = "";
    if (!items || items.length === 0) {
      metaEl.textContent = "empty (0/256)";
      const msg = document.createElement("div");
      msg.className = "stack-empty-msg";
      msg.textContent = "isEmpty() == true";
      wellEl.appendChild(msg);
      return;
    }

    metaEl.textContent = "size " + items.length + "/256";
    items.forEach((val, idx) => {
      const el = document.createElement("div");
      const isTop = idx === items.length - 1;
      el.className = "stack-item" + (isTop ? " is-top" : "");

      const label = document.createElement("span");
      label.textContent = isNumeric ? formatNumber(val) : String(val);
      el.appendChild(label);

      if (isTop) {
        const tag = document.createElement("span");
        tag.className = "stack-top-tag";
        tag.textContent = "TOP";
        el.appendChild(tag);
      }
      wellEl.appendChild(el);
    });
  }

  function renderTraceLog(steps) {
    traceLogList.innerHTML = "";
    steps.forEach((s, idx) => {
      const row = document.createElement("div");
      row.className = "trace-row";
      row.dataset.idx = String(idx);

      const c1 = document.createElement("span");
      c1.className = "trace-idx";
      c1.textContent = "#" + s.step_index;

      const c2 = document.createElement("span");
      c2.className = "trace-act";
      c2.textContent = s.action;

      const c3 = document.createElement("span");
      c3.className = "trace-desc";
      c3.textContent = s.description;

      row.appendChild(c1);
      row.appendChild(c2);
      row.appendChild(c3);
      row.addEventListener("click", () => {
        stopPlayback();
        goToStep(idx);
      });
      traceLogList.appendChild(row);
    });
  }

  /* -------------------------------------------------------------------------
   * 4. Step Navigation & Playback
   * ------------------------------------------------------------------------- */
  function goToStep(idx) {
    if (!engineData || !engineData.trace || engineData.trace.length === 0) return;
    const total = engineData.trace.length;
    currentStepIdx = Math.max(0, Math.min(idx, total - 1));
    updateStepUI();
  }

  function updateStepUI() {
    const trace = engineData && engineData.trace ? engineData.trace : [];
    const total = trace.length;

    if (total === 0 || currentStepIdx < 0) {
      stepCounter.textContent = "Step 0 / 0";
      stepActionBadge.textContent = "READY";
      stepDescText.textContent = "Click Evaluate or Step-by-Step to run the C11 DSA engine.";
      renderPostfixQueue([]);
      renderStack(opStackWell, opStackMeta, [], false);
      renderStack(valStackWell, valStackMeta, [], true);
      phasePills.forEach((p) => p.classList.remove("active"));
      return;
    }

    const step = trace[currentStepIdx];
    stepCounter.textContent = "Step " + (currentStepIdx + 1) + " / " + total;
    stepActionBadge.textContent = step.action;
    stepDescText.textContent = step.description;

    phasePills.forEach((p) => {
      p.classList.toggle("active", p.dataset.phase === step.phase);
    });

    /* If we are in postfix_eval phase and output_queue is empty on step, show full postfix */
    if (step.phase === "postfix_eval" && engineData.postfix_tokens) {
      renderPostfixQueue(engineData.postfix_tokens.map((t) => t.lexeme));
    } else {
      renderPostfixQueue(step.output_queue || []);
    }

    renderStack(opStackWell, opStackMeta, step.op_stack || [], false);
    renderStack(valStackWell, valStackMeta, step.val_stack || [], true);

    /* Highlight active trace row */
    const rows = traceLogList.querySelectorAll(".trace-row");
    rows.forEach((r, i) => {
      const active = i === currentStepIdx;
      r.classList.toggle("active", active);
      if (active) {
        r.scrollIntoView({ block: "nearest", behavior: "smooth" });
      }
    });
  }

  function startPlayback() {
    if (!engineData || !engineData.trace || engineData.trace.length === 0) return;
    if (currentStepIdx >= engineData.trace.length - 1) {
      currentStepIdx = 0;
      updateStepUI();
    }
    btnPlayPause.textContent = "⏸";
    const delay = Number(speedRange.value) || 600;
    playTimer = setInterval(() => {
      if (currentStepIdx < engineData.trace.length - 1) {
        goToStep(currentStepIdx + 1);
      } else {
        stopPlayback();
      }
    }, delay);
  }

  function stopPlayback() {
    if (playTimer) {
      clearInterval(playTimer);
      playTimer = null;
    }
    btnPlayPause.textContent = "▶";
  }

  /* -------------------------------------------------------------------------
   * 5. SVG Expression Tree Renderer & Traversal Animator
   * ------------------------------------------------------------------------- */
  function renderExpressionTree(root) {
    treeSvg.innerHTML = "";
    if (!root) {
      const txt = document.createElementNS("http://www.w3.org/2000/svg", "text");
      txt.setAttribute("x", "400");
      txt.setAttribute("y", "180");
      txt.setAttribute("text-anchor", "middle");
      txt.setAttribute("fill", "#6e7681");
      txt.setAttribute("font-family", "JetBrains Mono, monospace");
      txt.setAttribute("font-size", "13");
      txt.textContent = "No expression tree available";
      treeSvg.appendChild(txt);
      return;
    }

    /* Compute inorder X positions and depth Y positions */
    let xCounter = 0;
    const positions = new Map();
    let maxDepth = 0;

    function layout(node, depth) {
      if (!node) return;
      maxDepth = Math.max(maxDepth, depth);
      layout(node.left, depth + 1);
      positions.set(node.id, { node, gx: xCounter++, gy: depth });
      layout(node.right, depth + 1);
    }
    layout(root, 0);

    const totalNodes = Math.max(1, xCounter);
    const width = Math.max(800, totalNodes * 72);
    const height = Math.max(320, (maxDepth + 1) * 78 + 40);
    treeSvg.setAttribute("viewBox", "0 0 " + width + " " + height);

    const padX = 48;
    const padY = 42;
    const stepX = totalNodes > 1 ? (width - 2 * padX) / (totalNodes - 1) : 0;
    const stepY = maxDepth > 0 ? (height - 2 * padY) / maxDepth : 0;

    function coords(id) {
      const p = positions.get(id);
      return {
        x: totalNodes === 1 ? width / 2 : padX + p.gx * stepX,
        y: padY + p.gy * stepY
      };
    }

    /* Draw edges first */
    function drawEdges(node) {
      if (!node) return;
      const p1 = coords(node.id);
      [node.left, node.right].forEach((child) => {
        if (!child) return;
        const p2 = coords(child.id);
        const path = document.createElementNS("http://www.w3.org/2000/svg", "path");
        const midY = (p1.y + p2.y) / 2;
        path.setAttribute("d", `M ${p1.x} ${p1.y} C ${p1.x} ${midY}, ${p2.x} ${midY}, ${p2.x} ${p2.y}`);
        path.setAttribute("fill", "none");
        path.setAttribute("stroke", "#30363d");
        path.setAttribute("stroke-width", "2");
        treeSvg.appendChild(path);
        drawEdges(child);
      });
    }
    drawEdges(root);

    /* Draw nodes */
    const colorMap = {
      NUMBER: "#39c5cf",
      OPERATOR: "#d29922",
      UNARY_OP: "#f85149",
      FUNCTION: "#a371f7"
    };

    positions.forEach(({ node }) => {
      const { x, y } = coords(node.id);
      const g = document.createElementNS("http://www.w3.org/2000/svg", "g");
      g.setAttribute("class", "tree-node");
      g.setAttribute("data-node-id", String(node.id));

      const circle = document.createElementNS("http://www.w3.org/2000/svg", "circle");
      circle.setAttribute("cx", String(x));
      circle.setAttribute("cy", String(y));
      circle.setAttribute("r", "20");
      circle.setAttribute("fill", "#161b22");
      circle.setAttribute("stroke", colorMap[node.type] || "#388bfd");
      circle.setAttribute("stroke-width", "2.2");

      const label = document.createElementNS("http://www.w3.org/2000/svg", "text");
      label.setAttribute("x", String(x));
      label.setAttribute("y", String(y + 4));
      label.setAttribute("text-anchor", "middle");
      label.setAttribute("fill", "#e6edf3");
      label.setAttribute("font-family", "JetBrains Mono, monospace");
      label.setAttribute("font-size", node.label.length > 4 ? "10" : "12");
      label.setAttribute("font-weight", "600");
      label.textContent = node.label;

      const title = document.createElementNS("http://www.w3.org/2000/svg", "title");
      title.textContent = `${node.type}: ${node.label} (subtree = ${formatNumber(node.value)})`;

      g.appendChild(title);
      g.appendChild(circle);
      g.appendChild(label);
      treeSvg.appendChild(g);
    });
  }

  function stopTraversalAnim() {
    if (travTimer) {
      clearInterval(travTimer);
      travTimer = null;
    }
  }

  function animateTraversal(kind) {
    if (!engineData || !engineData.traversals || !engineData.traversals[kind]) return;
    stopTraversalAnim();

    document.querySelectorAll(".trav-btn").forEach((b) => {
      b.classList.toggle("active", b.dataset.trav === kind);
    });

    const seq = engineData.traversals[kind];
    const seqText = seq.map((n) => n.label).join("  →  ");
    traversalOutput.innerHTML = `<span class="trav-label">${kind.toUpperCase()}:</span><span class="trav-seq">${seqText}</span>`;

    let i = 0;
    const highlight = () => {
      treeSvg.querySelectorAll(".tree-node circle").forEach((c) => {
        c.setAttribute("fill", "#161b22");
      });
      if (i >= seq.length) {
        stopTraversalAnim();
        return;
      }
      const target = treeSvg.querySelector(`.tree-node[data-node-id="${seq[i].id}"] circle`);
      if (target) {
        target.setAttribute("fill", "#1f6feb");
      }
      i++;
    };
    highlight();
    travTimer = setInterval(highlight, 450);
  }

  /* -------------------------------------------------------------------------
   * 6. Calculator Keypad & Event Listeners
   * ------------------------------------------------------------------------- */
  function insertAtCursor(text) {
    const start = exprInput.selectionStart ?? exprInput.value.length;
    const end = exprInput.selectionEnd ?? exprInput.value.length;
    const before = exprInput.value.slice(0, start);
    const after = exprInput.value.slice(end);
    exprInput.value = before + text + after;
    const nextPos = start + text.length;
    exprInput.setSelectionRange(nextPos, nextPos);
    exprInput.focus();
  }

  document.querySelectorAll(".key[data-insert]").forEach((btn) => {
    btn.addEventListener("click", () => {
      insertAtCursor(btn.dataset.insert);
    });
  });

  btnClear.addEventListener("click", () => {
    exprInput.value = "";
    exprInput.focus();
  });

  btnBackspace.addEventListener("click", () => {
    const start = exprInput.selectionStart ?? exprInput.value.length;
    const end = exprInput.selectionEnd ?? exprInput.value.length;
    if (start !== end) {
      exprInput.value = exprInput.value.slice(0, start) + exprInput.value.slice(end);
      exprInput.setSelectionRange(start, start);
    } else if (start > 0) {
      exprInput.value = exprInput.value.slice(0, start - 1) + exprInput.value.slice(start);
      exprInput.setSelectionRange(start - 1, start - 1);
    }
    exprInput.focus();
  });

  btnEvaluate.addEventListener("click", () => runEvaluation(false));
  btnKeyEval.addEventListener("click", () => runEvaluation(false));
  btnStepMode.addEventListener("click", () => runEvaluation(true));

  exprInput.addEventListener("keydown", (e) => {
    if (e.key === "Enter") {
      e.preventDefault();
      runEvaluation(false);
    }
  });

  exampleSelect.addEventListener("change", () => {
    if (exampleSelect.value) {
      exprInput.value = exampleSelect.value;
      runEvaluation(false);
      exampleSelect.value = "";
    }
  });

  btnReset.addEventListener("click", () => { stopPlayback(); goToStep(0); });
  btnPrev.addEventListener("click", () => { stopPlayback(); goToStep(currentStepIdx - 1); });
  btnNext.addEventListener("click", () => { stopPlayback(); goToStep(currentStepIdx + 1); });
  btnEnd.addEventListener("click", () => {
    stopPlayback();
    if (engineData && engineData.trace) goToStep(engineData.trace.length - 1);
  });

  btnPlayPause.addEventListener("click", () => {
    if (playTimer) stopPlayback();
    else startPlayback();
  });

  speedRange.addEventListener("input", () => {
    if (playTimer) {
      stopPlayback();
      startPlayback();
    }
  });

  document.querySelectorAll(".trav-btn").forEach((btn) => {
    btn.addEventListener("click", () => animateTraversal(btn.dataset.trav));
  });

  /* Initial boot */
  checkEngineHealth();
  runEvaluation(false);
})();
