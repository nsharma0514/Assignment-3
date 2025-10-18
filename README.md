# CS525 – Programming Assignment 3: Record Manager  
**Course:** Advanced Database Organization (Fall 2025)  

https://www.loom.com/share/04d1499a93234379b8ad6710dc74cd66?sid=309e0e5d-8d5e-43cb-a1fa-eb6987e00f42  


## Overview  
In this assignment, I implemented a **Record Manager** which sits on top of my **Buffer Manager (Assignment 2)** and **Storage Manager (Assignment 1)**.  
The goal was to manage tables that store records with a fixed schema, and to perform operations like insert, delete, update, read, and scan.  

Each table is saved as a file made up of pages.  
- **Page 0** keeps the table information (number of tuples, record size).  
- **Page 1 and onward** store the actual records.  
- Every page uses a small bitmap to keep track of which slots are full or empty.  

---

## Functions Implemented  

### 1. Initialization  
- **`initRecordManager()`** – sets up the Record Manager and initializes the Storage Manager.  
- **`shutdownRecordManager()`** – closes everything down when we’re done.  

### 2. Table Management  
- **`createTable()`** – makes a new table file and writes table info on page 0.  
- **`openTable()`** – opens an existing table and loads its metadata.  
- **`closeTable()`** – saves the changes and shuts down the buffer pool.  
- **`deleteTable()`** – removes the table file from disk.  
- **`getNumTuples()`** – returns how many records are currently in the table.  

### 3. Record Operations  
- **`insertRecord()`** – finds a free slot using the bitmap, stores the record, and assigns it a record ID (RID).  
- **`deleteRecord()`** – marks that record’s slot as empty again.  
- **`updateRecord()`** – updates the record data in place.  
- **`getRecord()`** – reads a record using its RID (page and slot).  

Each record has a simple structure like:
```c
typedef struct RID {
    int page;
    int slot;
} RID;


# Example Run  

###  Compiling  
bash
make clean
make


---

### Running the main test file  
bash
./test_assign3_1

**Output:**

inserted RID=(1,0)
inserted RID=(1,1)
inserted RID=(1,2)
tuples=3
scan id=2


###  Running the expression test  
```bash
./test_expr

**Output:**

equal? true