import React, { useState, useEffect, useMemo } from "react";
import "./PageReplacement.css";

const DEFAULT_REF_STRING = "1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5";

// Client-side simulation engine (matches C OS core logic: FIFO, LRU, Optimal, Clock)
function simulatePageReplacement(pages, frameCount, algorithm) {
  const frames = new Array(frameCount).fill(null);
  const steps = [];
  let pageFaults = 0;
  let pageHits = 0;

  // Algorithm helpers
  let fifoPointer = 0;
  let clockPointer = 0;
  const useBits = new Array(frameCount).fill(0);
  const lastUsed = new Array(frameCount).fill(-1);

  pages.forEach((page, stepIdx) => {
    const existingIdx = frames.indexOf(page);
    let isHit = false;
    let replacedIdx = -1;

    if (existingIdx !== -1) {
      isHit = true;
      pageHits++;
      lastUsed[existingIdx] = stepIdx;
      useBits[existingIdx] = 1;
    } else {
      pageFaults++;
      const emptyIdx = frames.indexOf(null);

      if (emptyIdx !== -1) {
        frames[emptyIdx] = page;
        lastUsed[emptyIdx] = stepIdx;
        useBits[emptyIdx] = 1;
        replacedIdx = emptyIdx;
      } else {
        if (algorithm === "FIFO") {
          replacedIdx = fifoPointer;
          fifoPointer = (fifoPointer + 1) % frameCount;
        } else if (algorithm === "LRU") {
          let lruIdx = 0;
          for (let i = 1; i < frameCount; i++) {
            if (lastUsed[i] < lastUsed[lruIdx]) lruIdx = i;
          }
          replacedIdx = lruIdx;
        } else if (algorithm === "Optimal") {
          let farthest = -1;
          let optIdx = 0;
          for (let i = 0; i < frameCount; i++) {
            const nextUse = pages.indexOf(frames[i], stepIdx + 1);
            if (nextUse === -1) {
              optIdx = i;
              break;
            }
            if (nextUse > farthest) {
              farthest = nextUse;
              optIdx = i;
            }
          }
          replacedIdx = optIdx;
        } else if (algorithm === "Clock") {
          while (useBits[clockPointer] === 1) {
            useBits[clockPointer] = 0;
            clockPointer = (clockPointer + 1) % frameCount;
          }
          replacedIdx = clockPointer;
          clockPointer = (clockPointer + 1) % frameCount;
        }

        frames[replacedIdx] = page;
        lastUsed[replacedIdx] = stepIdx;
        useBits[replacedIdx] = 1;
      }
    }

    steps.push({
      step: stepIdx + 1,
      page,
      frames: [...frames],
      isHit,
      replacedIdx,
    });
  });

  const total = pages.length || 1;
  return {
    steps,
    pageFaults,
    pageHits,
    hitRatio: ((pageHits / total) * 100).toFixed(2),
    faultRatio: ((pageFaults / total) * 100).toFixed(2),
  };
}

function parseReferenceString(raw) {
  return raw
    .split(/[\s,;]+/)
    .map((v) => v.trim())
    .filter((v) => v !== "")
    .map((v) => Number(v))
    .filter((n) => Number.isInteger(n) && n >= 0);
}

export default function PageReplacement() {
  const [refInput, setRefInput] = useState(DEFAULT_REF_STRING);
  const [algorithm, setAlgorithm] = useState("FIFO");
  const [framesA, setFramesA] = useState(3);
  const [framesB, setFramesB] = useState(4);
  const [compareMode, setCompareMode] = useState(true);
  const [currentStep, setCurrentStep] = useState(0);
  const [isPlaying, setIsPlaying] = useState(false);
  const [error, setError] = useState("");
  const [loading, setLoading] = useState(false);

  const pages = useMemo(() => parseReferenceString(refInput), [refInput]);

  useEffect(() => {
    if (refInput.trim() === "") {
      setError("");
    } else if (pages.length === 0) {
      setError("Please enter valid non-negative integers separated by commas or spaces.");
    } else {
      setError("");
    }
    setCurrentStep(0);
    setIsPlaying(false);
  }, [refInput, algorithm, framesA, framesB, pages.length]);

  const resultA = useMemo(
    () => (pages.length > 0 ? simulatePageReplacement(pages, framesA, algorithm) : null),
    [pages, framesA, algorithm]
  );

  const resultB = useMemo(
    () =>
      compareMode && pages.length > 0
        ? simulatePageReplacement(pages, framesB, algorithm)
        : null,
    [pages, framesB, algorithm, compareMode]
  );

  // Auto-play animation
  useEffect(() => {
    if (!isPlaying || !resultA) return;
    if (currentStep >= resultA.steps.length) {
      setIsPlaying(false);
      return;
    }
    const timer = setTimeout(() => {
      setCurrentStep((prev) => prev + 1);
    }, 650);
    return () => clearTimeout(timer);
  }, [isPlaying, currentStep, resultA]);

  // File upload handler (.txt / .csv)
  const handleFileUpload = (e) => {
    const file = e.target.files?.[0];
    if (!file) return;
    setLoading(true);
    const reader = new FileReader();
    reader.onload = (ev) => {
      const content = String(ev.target?.result || "");
      setRefInput(content.trim());
      setLoading(false);
    };
    reader.onerror = () => {
      setError("Failed to read uploaded file. Please try again.");
      setLoading(false);
    };
    reader.readAsText(file);
  };

  const handlePlayToggle = () => {
    if (!resultA) return;
    if (currentStep >= resultA.steps.length) setCurrentStep(0);
    setIsPlaying((prev) => !prev);
  };

  const beladyDetected =
    compareMode &&
    resultA &&
    resultB &&
    framesB > framesA &&
    resultB.pageFaults > resultA.pageFaults;

  const renderMatrix = (title, frameCount, result) => {
    if (!result) return null;
    const visibleSteps = result.steps.slice(0, currentStep === 0 ? result.steps.length : currentStep);

    return (
      <div className="matrix-card">
        <div className="matrix-header">
          <h3>
            {title} — {frameCount} Frames ({algorithm})
          </h3>
          <div className="counters">
            <span className="badge hit">Hits: {result.pageHits} ({result.hitRatio}%)</span>
            <span className="badge fault">Faults: {result.pageFaults} ({result.faultRatio}%)</span>
          </div>
        </div>

        <div className="matrix-scroll">
          <table className="frame-table">
            <thead>
              <tr>
                <th>Frame</th>
                {visibleSteps.map((s) => (
                  <th key={s.step} className="page-col">
                    {s.page}
                  </th>
                ))}
              </tr>
            </thead>
            <tbody>
              {Array.from({ length: frameCount }).map((_, rIdx) => (
                <tr key={rIdx}>
                  <td className="frame-label">F{rIdx}</td>
                  {visibleSteps.map((s) => {
                    const isReplaced = !s.isHit && s.replacedIdx === rIdx;
                    return (
                      <td
                        key={s.step}
                        className={`frame-cell ${isReplaced ? "cell-replaced" : ""} ${
                          s.isHit && s.frames[rIdx] === s.page ? "cell-hit" : ""
                        }`}
                      >
                        {s.frames[rIdx] !== null ? s.frames[rIdx] : "-"}
                      </td>
                    );
                  })}
                </tr>
              ))}
              <tr className="status-row">
                <td className="frame-label">Status</td>
                {visibleSteps.map((s) => (
                  <td key={s.step} className={s.isHit ? "status-hit" : "status-fault"}>
                    {s.isHit ? "H" : "F"}
                  </td>
                ))}
              </tr>
            </tbody>
          </table>
        </div>
      </div>
    );
  };

  return (
    <div className="pr-container">
      <header className="pr-header">
        <h1>Page Replacement &amp; Belady&apos;s Anomaly Visualizer</h1>
        <p>MemLab · Sprint 3 Deliverable · Muhammad Ali</p>
      </header>

      <section className="pr-controls">
        <div className="control-group full-width">
          <label htmlFor="ref-string">Reference String (comma or space separated)</label>
          <input
            id="ref-string"
            type="text"
            value={refInput}
            onChange={(e) => setRefInput(e.target.value)}
            placeholder="e.g., 1, 2, 3, 4, 1, 2, 5, 1, 2, 3, 4, 5"
          />
        </div>

        <div className="control-group">
          <label htmlFor="file-upload">Upload Reference File (.txt/.csv)</label>
          <input id="file-upload" type="file" accept=".txt,.csv" onChange={handleFileUpload} />
        </div>

        <div className="control-group">
          <label htmlFor="algo-select">Algorithm</label>
          <select id="algo-select" value={algorithm} onChange={(e) => setAlgorithm(e.target.value)}>
            <option value="FIFO">FIFO</option>
            <option value="LRU">LRU</option>
            <option value="Optimal">Optimal</option>
            <option value="Clock">Clock (Second-Chance)</option>
          </select>
        </div>

        <div className="control-group">
          <label htmlFor="frames-a">Primary Frames</label>
          <input
            id="frames-a"
            type="number"
            min="1"
            max="10"
            value={framesA}
            onChange={(e) => setFramesA(Math.max(1, Number(e.target.value)))}
          />
        </div>

        <div className="control-group">
          <label>
            <input
              type="checkbox"
              checked={compareMode}
              onChange={(e) => setCompareMode(e.target.checked)}
            />{" "}
            Side-by-Side Comparison
          </label>
          {compareMode && (
            <input
              type="number"
              min="1"
              max="10"
              value={framesB}
              onChange={(e) => setFramesB(Math.max(1, Number(e.target.value)))}
            />
          )}
        </div>
      </section>

      <div className="playback-bar">
        <button onClick={handlePlayToggle} disabled={!resultA}>
          {isPlaying ? "Pause" : "Auto-Play"}
        </button>
        <button
          onClick={() => setCurrentStep((s) => Math.max(1, s - 1))}
          disabled={!resultA || currentStep <= 1}
        >
          Prev Step
        </button>
        <button
          onClick={() => setCurrentStep((s) => Math.min(resultA.steps.length, s + 1))}
          disabled={!resultA || currentStep >= resultA.steps.length}
        >
          Next Step
        </button>
        <button onClick={() => { setIsPlaying(false); setCurrentStep(resultA ? resultA.steps.length : 0); }}>
          Show All
        </button>
        <button onClick={() => { setIsPlaying(false); setCurrentStep(0); }}>Reset</button>
        <span className="step-indicator">
          Step: {currentStep === 0 && resultA ? resultA.steps.length : currentStep} /{" "}
          {resultA ? resultA.steps.length : 0}
        </span>
      </div>

      {loading && <div className="state-box loading">Loading file...</div>}
      {error && <div className="state-box error">{error}</div>}
      {!loading && !error && pages.length === 0 && (
        <div className="state-box empty">
          Enter or upload a reference string to start the simulation.
        </div>
      )}

      {beladyDetected && (
        <div className="belady-alert">
          <strong>Belady&apos;s Anomaly Detected!</strong> Increasing frames from {framesA} to{" "}
          {framesB} increased page faults from {resultA.pageFaults} to {resultB.pageFaults}.
        </div>
      )}

      {!loading && !error && pages.length > 0 && (
        <div className={`matrix-grid ${compareMode ? "two-col" : "one-col"}`}>
          {renderMatrix("Config A", framesA, resultA)}
          {compareMode && renderMatrix("Config B", framesB, resultB)}
        </div>
      )}
    </div>
  );
}
