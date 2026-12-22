const POLICIES = ["first_fit", "best_fit", "worst_fit", "next_fit"];

function pickBlock(blocks, size, policy, cursor) {
  if (policy === "first_fit") return blocks.findIndex((b) => b.free && b.size >= size);
  let idx = -1;
  blocks.forEach((b, i) => {
    if (!b.free || b.size < size) return;
    if (policy === "best_fit" && (idx === -1 || b.size < blocks[idx].size)) idx = i;
    if (policy === "worst_fit" && (idx === -1 || b.size > blocks[idx].size)) idx = i;
  });
  if (policy === "next_fit") {
    for (let k = 0; k < blocks.length; k++) {
      const i = (cursor + k) % blocks.length;
      if (blocks[i].free && blocks[i].size >= size) return i;
    }
  }
  return idx;
}

function mergeFree(blocks) {
  return blocks.reduce((acc, b) => {
    const prev = acc[acc.length - 1];
    if (prev && prev.free && b.free) prev.size += b.size;
    else acc.push({ ...b });
    return acc;
  }, []);
}const POLICIES = ["first_fit", "best_fit", "worst_fit", "next_fit"];

function pickBlock(blocks, size, policy, cursor) {
  if (policy === "first_fit") return blocks.findIndex((b) => b.free && b.size >= size);
  let idx = -1;
  blocks.forEach((b, i) => {
    if (!b.free || b.size < size) return;
    if (policy === "best_fit" && (idx === -1 || b.size < blocks[idx].size)) idx = i;
    if (policy === "worst_fit" && (idx === -1 || b.size > blocks[idx].size)) idx = i;
  });
  if (policy === "next_fit") {
    for (let k = 0; k < blocks.length; k++) {
      const i = (cursor + k) % blocks.length;
      if (blocks[i].free && blocks[i].size >= size) return i;
    }
  }
  return idx;
}

function mergeFree(blocks) {
  return blocks.reduce((acc, b) => {
    const prev = acc[acc.length - 1];
    if (prev && prev.free && b.free) prev.size += b.size;
    else acc.push({ ...b });
    return acc;
  }, []);
}

function simulateContiguousAllocation({ total_memory, policy, operations }) {
  if (!Number.isInteger(total_memory) || total_memory <= 0) throw new Error("Bad memory");
  if (!POLICIES.includes(policy)) throw new Error("Bad policy");
  if (!Array.isArray(operations) || operations.length === 0) throw new Error("Bad operations");
  let blocks = [{ pid: null, size: total_memory, free: true }];
  let cursor = 0;

  for (const op of operations) {
    if (op.type === "alloc") {
      const i = pickBlock(blocks, op.size, policy, cursor);
      if (i !== -1) {
        const rem = blocks[i].size - op.size;
        const next = [{ pid: op.pid, size: op.size, free: false }];
        if (rem > 0) next.push({ pid: null, size: rem, free: true });
        blocks.splice(i, 1, ...next);
        cursor = (i + 1) % blocks.length;
      }
    } else if (op.type === "free") {
      blocks = mergeFree(blocks.map((b) => (!b.free && b.pid === op.pid ? { pid: null, size: b.size, free: true } : b)));
      cursor = 0;
    }
  }

const express = require("express");

const { spawn } = require("child_process");

const path = require("path");



const router = express.Router();

const VALID_POLICIES = ["first_fit", "best_fit", "worst_fit", "next_fit"];

const CORE_BIN = process.env.ALLOCATOR_BIN || path.resolve(__dirname, "../../../os_core/bin/memlab_allocator");



function callAllocatorCore(payload, timeoutMs = 2000) {

  return new Promise((resolve, reject) => {
  
      const child = spawn(CORE_BIN);
      
          let stdout = "";
          
              let stderr = "";
              
                  let timedOut = false;
                  
                  
                  
                      const timer = setTimeout(() => {
                      
                            timedOut = true;
                            
                                  child.kill("SIGKILL");
                                  
                                      }, timeoutMs);
                                      
                                      
                                      
                                          child.stdout.on("data", (chunk) => (stdout += chunk.toString()));
                                          
                                              child.stderr.on("data", (chunk) => (stderr += chunk.toString()));
                                              
                                              
                                              
                                                  child.on("error", (err) => {
                                                  
                                                        clearTimeout(timer);
                                                        
                                                              reject({ status: 502, message: `Failed to start C binary: ${err.message}` });
                                                              
                                                                  });child.on("close", (code) => {
                                                                  
                                                                        clearTimeout(timer);
                                                                        
                                                                              if (timedOut) {
                                                                              
                                                                                      return reject({ status: 504, message: "OS core timed out." });
                                                                                      
                                                                                            }
                                                                                            
                                                                                                  if (code !== 0) {
                                                                                                  
                                                                                                          return reject({ status: 500, message: stderr.trim() || `OS core exited with code ${code}` });
                                                                                                          
                                                                                                                }
                                                                                                                
                                                                                                                      try {
                                                                                                                      
                                                                                                                              resolve(JSON.parse(stdout));
                                                                                                                              
                                                                                                                                    } catch {
                                                                                                                                    
                                                                                                                                            reject({ status: 500, message: "OS core returned invalid JSON." });
                                                                                                                                            
                                                                                                                                                  }
                                                                                                                                                  
                                                                                                                                                      });
                                                                                                                                                      
                                                                                                                                                      
                                                                                                                                                      
                                                                                                                                                          child.stdin.write(JSON.stringify(payload) + "\n");
                                                                                                                                                          
                                                                                                                                                              child.stdin.end();
                                                                                                                                                              
                                                                                                                                                                });
                                                                                                                                                                
                                                                                                                                                                }
                                                                                                                                                                
                                                                                                                                                                
                                                                                                                                                                
                                                                                                                                                                router.post("/allocation", async (req, res) => {
                                                                                                                                                                
                                                                                                                                                                  const { total_memory, policy, operations } = req.body || {};
                                                                                                                                                                  
                                                                                                                                                                  
                                                                                                                                                                  
                                                                                                                                                                    if (!Number.isInteger(total_memory) || total_memory <= 0) {
                                                                                                                                                                    
                                                                                                                                                                        return res.status(400).json({ ok: false, error: "total_memory must be a positive integer." });
                                                                                                                                                                        
                                                                                                                                                                          }
                                                                                                                                                                          
                                                                                                                                                                            if (!VALID_POLICIES.includes(policy)) {
                                                                                                                                                                            
                                                                                                                                                                                return res.status(400).json({ ok: false, error: `policy must be one of: ${VALID_POLICIES.join(", ")}` });
if (!Array.isArray(operations) || operations.length === 0) {

    return res.status(400).json({ ok: false, error: "operations must be a non-empty array." });
    
      }
      
      
      
        try {
        
            const result = await callAllocatorCore({ total_memory, policy, operations });
            
                return res.status(200).json({ ok: true, result });
                
                  } catch (err) {
                  
                      return res.status(err.status || 500).json({ ok: false, error: err.message });
                      
                        }
                        
                        });
                        
                        
                        
                        module.exports = router;                                                                                                                                                      
