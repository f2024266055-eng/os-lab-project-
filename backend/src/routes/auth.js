const express = require("express");

const bcrypt = require("bcryptjs");

const jwt = require("jsonwebtoken");



const router = express.Router();

const JWT_SECRET = process.env.JWT| "memlab_sprint2_secret";



const users = [];



router.post("/register", async (req, res) => {

  const { name, email, password } = req.body || {};
  
  
  
    if (!name || !email || !password || password.length < 6) {
    
        return res.status(400).json({
        
              ok: false,
              
                    error: "Name, email, and a password of at least 6 characters are required."
                    
                        });
                        
                          }
                          const normalizedEmail = email.trim().toLowerCase();
                          
                            if (users.some((u) => u.email === normalizedEmail)) {
                            
                                return res.status(409).json({
                                
                                      ok: false,
                                      
                                            error: "Email is already registered."
                                            
                                                });
                                                
                                                  }
                                                  
                                                  
                                                  
                                                    const passwordHash = await bcrypt.hash(password, 10);
                                                    
                                                      const user = { id: users.length + 1, name: name.trim(), email: normalizedEmail, passwordHash };
                                                      
                                                        users.push(user);
                                                        
                                                        
                                                        
                                                          const token = jwt.sign({ id: user.id, email: user.email }, JWT_SECRET, { expiresIn: "2h" });
                                                          
                                                            return res.status(201).json({
                                                            
                                                                ok: true,
                                                                
                                                                    token,
                                                                    
                                                                        user: { id: user.id, name: user.name, email: user.email }
                                                                        
                                                                          });
                                                                          
                                                                          });router.post("/login", async (req, res) => {
                                                                          
                                                                            const { email, password } = req.body || {};
                                                                            
                                                                            
                                                                            
                                                                              if (!email || !password) {
                                                                              
                                                                                  return res.status(400).json({
                                                                                  
                                                                                        ok: false,
                                                                                        
                                                                                              error: "Email and password are required."
                                                                                              
                                                                                                  });
                                                                                                  
                                                                                                    }
                                                                                                    
                                                                                                    
                                                                                                    
                                                                                                      const user = users.find((u) => u.email === email.trim().toLowerCase());
                                                                                                      
                                                                                                        const valid = user ? await bcrypt.compare(password, user.passwordHash) : false;
                                                                                                        
                                                                                                        
                                                                                                        
                                                                                                          if (!valid) {
                                                                                                          
                                                                                                              return res.status(401).json({
                                                                                                              
                                                                                                                    ok: false,
                                                                                                                    
                                                                                                                          error: "Invalid email or password."
                                                                                                                          
                                                                                                                              });
                                                                                                                              
                                                                                                                                }
                                                                                                                                
                                                                                                                                
                                                                                                                                
                                                                                                                                  const token = jwt.sign({ id: user.id, email: user.email }, JWT_SECRET, { expiresIn: "2h" });
                                                                                                                                  
                                                                                                                                    return res.status(200).json({
                                                                                                                                    
                                                                                                                                        ok: true,
                                                                                                                                        
                                                                                                                                            token,
                                                                                                                                            
                                                                                                                                                user: { id: user.id, name: user.name, email: user.email }
                                                                                                                                                
                                                                                                                                                  });
                                                                                                                                                  
                                                                                                                                                  });
                                                                                                                                                  
                                                                                                                                                  
                                                                                                                                                  
                                                                                                                                                  module.exports = router;                                                   

                                                                                                        
                                                                                                        

