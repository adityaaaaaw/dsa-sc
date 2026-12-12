# Inventory Expiry and Replenishment Priority Manager

**Course:** Advanced Data Structures  
**Learning Group:** 10  
**Programming Language:** C++  
**Compiler Standard:** C++17

## 1. Project Overview

The Inventory Expiry and Replenishment Priority Manager is a C++ application designed to manage product inventory, batch expiry dates and replenishment priorities.

The project demonstrates the practical implementation of five data structures from the Advanced Data Structures syllabus.

## 2. Data Structures Used

1. **Hash Table (Separate Chaining):** Used for efficient SKU lookup.
2. **Singly Linked List:** Used to maintain multiple batches for each product.
3. **Queue (FIFO):** Used to process inventory events in the order they are received.
4. **AVL Tree:** Used to organize batch expiry information.
5. **Max-Heap (Priority Queue):** Used to prioritize products requiring replenishment.

## 3. Features

- Add new products using SKU IDs.
- Receive inventory batches.
- Process inventory events in FIFO order.
- Sell products using FEFO (First Expiry, First Out).
- Process valid product returns.
- Maintain batch expiry information.
- Generate expiry-date reports.
- Display replenishment priorities.
- Validate invalid operations and prevent negative stock.

## 4. Project Structure

```text
dsa-sc/
│
├── inventory_manager.cpp
└── README.md
```

## 5. Requirements

To compile and execute this project, you need:

- A C++ compiler supporting C++17.
- GCC or MinGW (for Windows).
- A terminal or command prompt.

## 6. Compilation Instructions

Open the terminal in the project directory.

Compile the source code using:

```bash
g++ -std=c++17 inventory_manager.cpp -o inventory
```

## 7. Execution Instructions

**Windows:**

```bash
inventory.exe
```

**Linux/macOS:**

```bash
./inventory
```

## 8. Sample Execution

The program demonstrates:

1. Adding products to the inventory.
2. Receiving product batches.
3. Displaying product and batch information.
4. Generating expiry reports.
5. Processing sales using FEFO.
6. Processing product returns.
7. Displaying replenishment priorities.
8. Rejecting invalid sales when stock is insufficient.

## 9. Simulation Details

The project uses a fixed simulation date:

`2026-12-12`

Using a fixed date ensures that the sample results are reproducible.

## 10. GitHub Repository

**Repository:** https://github.com/adityaaaaaw/dsa-sc

**Source Code:** https://github.com/adityaaaaaw/dsa-sc/blob/main/inventory_manager.cpp

## 11. Conclusion

This project demonstrates how custom data structures can be combined to solve an inventory management problem. It focuses on efficient product lookup, batch management, event processing, expiry tracking and replenishment prioritization.
