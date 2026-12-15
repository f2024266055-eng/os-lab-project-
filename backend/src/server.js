const express = require("express");

const authRoutes = require("./routes/auth");

const allocationRoutes = require("./routes/allocation");



const app = express();

app.use(express.json());



app.use("/api/auth", authRoutes);

app.use("/api/simulate", allocationRoutes);



app.use((_req, res) => {

  res.status(404).json({ ok: false, error: "Endpoint not found." });
  
  });
  
  
  
  app.use((err, _req, res, _next) => {
  
    const status = err.status || 500;
    
      res.status(status).json({ ok: false, error: err.message || "Internal server error." });
      
      });
      
      
      
      const PORT = process.env.PORT || 4000;
      
      app.listen(PORT, () => console.log(`Server running on port ${PORT}`));const express = require("express");
      
      const authRoutes = require("./routes/auth");
      
      const allocationRoutes = require("./routes/allocation");
      
      
      
      const app = express();
      
      app.use(express.json());
      
      
      
      app.use("/api/auth", authRoutes);
      
      app.use("/api/simulate", allocationRoutes);
      
      
      
      app.use((_req, res) => {
      
        res.status(404).json({ ok: false, error: "Endpoint not found." });
        
        });
        
        
        
        app.use((err, _req, res, _next) => {
        
          const status = err.status || 500;
          
            res.status(status).json({ ok: false, error: err.message || "Internal server error." });
            
            });
            
            
            
            const PORT = process.env.PORT || 4000;
            
            app.listen(PORT, () => console.log(`Server running on port ${PORT}`));
