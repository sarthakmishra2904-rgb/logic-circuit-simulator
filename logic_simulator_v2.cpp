/*
 * Digital Logic Circuit Simulator - v2.1 (C++)
 * A netlist-driven gate-level simulator.
 *
 * FEATURES:
 *   - Reads a CIRCUIT DESCRIPTION (netlist) from a text file
 *   - Design any combinational circuit WITHOUT changing this code
 *   - Automatically generates the full truth table
 *   - Reports clear, line-numbered errors for a bad netlist
 *   - Checks every wire is driven before it is used
 *
 * Netlist format (one statement per line, # starts a comment):
 *   INPUTS  A B Cin           <- the circuit's primary inputs
 *   XOR  s1  A B              <- GATETYPE  outputWire  inputWire(s)
 *   NOT  n1  A                <- NOT takes only one input
 *   OUTPUTS Sum Carry         <- which wires to show as outputs
 *
 * Supported gates: AND OR NOT NAND NOR XOR XNOR
 *
 * Compile:  g++ -o logic_simulator logic_simulator_v2.cpp
 * Run:      ./logic_simulator full_adder.txt
 */

#include <iostream>
#include <iomanip>
#include <fstream>
#include <sstream>
#include <vector>
#include <map>
#include <set>
#include <string>
using namespace std;

// ---------- 1. THE GATES ----------
// Primitive gate logic. Everything else is built by wiring these together.

int applyGate(const string& type, int a, int b) {
    if (type == "AND")  return (a && b) ? 1 : 0;
    if (type == "OR")   return (a || b) ? 1 : 0;
    if (type == "NOT")  return a ? 0 : 1;              // uses 'a' only
    if (type == "NAND") return (a && b) ? 0 : 1;
    if (type == "NOR")  return (a || b) ? 0 : 1;
    if (type == "XOR")  return (a != b) ? 1 : 0;
    if (type == "XNOR") return (a != b) ? 0 : 1;
    return 0;
}

bool isSingleInputGate(const string& type) {
    return type == "NOT";
}

bool isKnownGate(const string& type) {
    return type == "AND"  || type == "OR"   || type == "NOT"  ||
           type == "NAND" || type == "NOR"  || type == "XOR"  ||
           type == "XNOR";
}


// ---------- 2. CIRCUIT REPRESENTATION ----------
// One Gate = one line of the netlist.

struct Gate {
    string type;    // e.g. "XOR"
    string out;     // output wire name
    string in1;     // first input wire name
    string in2;     // second input wire name (empty for NOT)
};

struct Circuit {
    vector<string> inputs;   // primary input wire names
    vector<string> outputs;  // wires we want to report
    vector<Gate>   gates;    // gates, in evaluation order
};


// ---------- 3. NETLIST PARSER ----------
// Reads the circuit description file and reports problems clearly.

bool loadNetlist(const string& filename, Circuit& circuit) {
    ifstream file(filename);
    if (!file) {
        cout << "ERROR: could not open file '" << filename << "'\n";
        cout << "  Check the name and that you are in the right folder (try: ls)\n";
        return false;
    }

    set<string> defined;   // wires that already have a value source
    string rawLine;
    int lineNumber = 0;

    while (getline(file, rawLine)) {
        lineNumber++;
        string line = rawLine;

        // Strip comments (everything after '#')
        size_t hash = line.find('#');
        if (hash != string::npos) line = line.substr(0, hash);

        // Break the line into words
        istringstream words(line);
        string keyword;
        if (!(words >> keyword)) continue;   // blank or comment-only line

        // --- Catch the two most common typos ---
        if (keyword == "INPUT" || keyword == "OUTPUT") {
            cout << "ERROR on line " << lineNumber << ": wrote '" << keyword
                 << "' but it must be plural -- '" << keyword << "S'\n";
            cout << "  Your line: " << rawLine << "\n";
            return false;
        }

        if (keyword == "INPUTS") {
            string name;
            while (words >> name) {
                circuit.inputs.push_back(name);
                defined.insert(name);
            }
            if (circuit.inputs.empty()) {
                cout << "ERROR on line " << lineNumber
                     << ": INPUTS line lists no wire names\n";
                cout << "  Your line: " << rawLine << "\n";
                return false;
            }
        }
        else if (keyword == "OUTPUTS") {
            string name;
            while (words >> name) circuit.outputs.push_back(name);
        }
        else {
            // It must be a gate line: TYPE out in1 [in2]
            if (!isKnownGate(keyword)) {
                cout << "ERROR on line " << lineNumber << ": '" << keyword
                     << "' is not a gate type or a keyword\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Valid gates:    AND OR NOT NAND NOR XOR XNOR\n";
                cout << "  Valid keywords: INPUTS OUTPUTS\n";
                return false;
            }

            Gate g;
            g.type = keyword;
            int needed = isSingleInputGate(g.type) ? 1 : 2;

            if (!(words >> g.out)) {
                cout << "ERROR on line " << lineNumber << ": " << g.type
                     << " has no output wire name\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Expected:  " << g.type << "  <output>  "
                     << (needed == 1 ? "<input>" : "<input1>  <input2>") << "\n";
                return false;
            }
            if (!(words >> g.in1)) {
                cout << "ERROR on line " << lineNumber << ": " << g.type
                     << " needs " << needed << " input wire(s), found 0\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Expected:  " << g.type << "  " << g.out << "  "
                     << (needed == 1 ? "<input>" : "<input1>  <input2>") << "\n";
                return false;
            }
            if (needed == 2 && !(words >> g.in2)) {
                cout << "ERROR on line " << lineNumber << ": " << g.type
                     << " needs 2 input wires, found only 1 ('" << g.in1 << "')\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Expected:  " << g.type << "  " << g.out
                     << "  " << g.in1 << "  <input2>\n";
                return false;
            }

            // Reject extra words -- usually a missing '#' on a comment
            string extra;
            if (words >> extra) {
                cout << "ERROR on line " << lineNumber << ": unexpected extra word '"
                     << extra << "'\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  A " << g.type << " gate takes exactly " << needed
                     << " input(s). Start a comment with '#'.\n";
                return false;
            }

            // --- Wire checks: every input must already be driven ---
            if (!defined.count(g.in1)) {
                cout << "ERROR on line " << lineNumber << ": wire '" << g.in1
                     << "' is used but never defined\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Add it to INPUTS, or make it the output of an earlier gate.\n";
                return false;
            }
            if (needed == 2 && !defined.count(g.in2)) {
                cout << "ERROR on line " << lineNumber << ": wire '" << g.in2
                     << "' is used but never defined\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Add it to INPUTS, or make it the output of an earlier gate.\n";
                return false;
            }
            if (defined.count(g.out)) {
                cout << "ERROR on line " << lineNumber << ": wire '" << g.out
                     << "' is driven twice\n";
                cout << "  Your line: " << rawLine << "\n";
                cout << "  Each wire may be driven by only one gate or input.\n";
                return false;
            }

            defined.insert(g.out);
            circuit.gates.push_back(g);
        }
    }

    // --- Whole-file checks ---
    if (circuit.inputs.empty()) {
        cout << "ERROR: netlist has no INPUTS line\n";
        return false;
    }
    if (circuit.outputs.empty()) {
        cout << "ERROR: netlist has no OUTPUTS line\n";
        return false;
    }
    for (size_t i = 0; i < circuit.outputs.size(); i++) {
        if (!defined.count(circuit.outputs[i])) {
            cout << "ERROR: output wire '" << circuit.outputs[i]
                 << "' is never produced by any gate or input\n";
            return false;
        }
    }
    if (circuit.inputs.size() > 16) {
        cout << "ERROR: " << circuit.inputs.size()
             << " inputs would need a huge truth table. Limit is 16.\n";
        return false;
    }
    return true;
}


// ---------- 4. SIMULATION ENGINE ----------
// Given values on the primary inputs, compute every wire in the circuit.

map<string, int> simulate(const Circuit& circuit,
                          const vector<int>& inputValues) {
    map<string, int> wire;   // wire name -> its value (0 or 1)

    // Drive the primary inputs
    for (size_t i = 0; i < circuit.inputs.size(); i++) {
        wire[circuit.inputs[i]] = inputValues[i];
    }

    // Evaluate each gate in order. Its inputs are already known.
    for (size_t i = 0; i < circuit.gates.size(); i++) {
        const Gate& g = circuit.gates[i];
        int a = wire[g.in1];
        int b = isSingleInputGate(g.type) ? 0 : wire[g.in2];
        wire[g.out] = applyGate(g.type, a, b);
    }

    return wire;
}


// ---------- 5. TRUTH TABLE GENERATOR ----------
// Loops over all 2^n input combinations and prints the outputs.

void printTruthTable(const Circuit& circuit) {
    int n = circuit.inputs.size();
    int combinations = 1 << n;          // 2^n  (bit shift = fast power of two)

    // Each column is as wide as its name, so everything lines up.
    int width = 0;

    cout << "\n";
    for (int i = 0; i < n; i++) {
        cout << setw(circuit.inputs[i].size() + 2) << circuit.inputs[i];
        width += circuit.inputs[i].size() + 2;
    }
    cout << "  |";
    width += 3;
    for (size_t i = 0; i < circuit.outputs.size(); i++) {
        cout << setw(circuit.outputs[i].size() + 2) << circuit.outputs[i];
        width += circuit.outputs[i].size() + 2;
    }
    cout << "\n" << string(width, '-') << "\n";

    // One row per input combination
    for (int combo = 0; combo < combinations; combo++) {
        vector<int> values(n);
        // Read combo's bits, most significant bit = first input
        for (int i = 0; i < n; i++) {
            values[i] = (combo >> (n - 1 - i)) & 1;
        }

        map<string, int> wire = simulate(circuit, values);

        for (int i = 0; i < n; i++)
            cout << setw(circuit.inputs[i].size() + 2) << values[i];
        cout << "  |";
        for (size_t i = 0; i < circuit.outputs.size(); i++) {
            string name = circuit.outputs[i];
            cout << setw(name.size() + 2) << wire[name];
        }
        cout << "\n";
    }
}


// ---------- 6. MAIN ----------

int main(int argc, char* argv[]) {
    if (argc < 2) {
        cout << "Usage: ./logic_simulator <netlist_file>\n";
        cout << "Example: ./logic_simulator full_adder.txt\n";
        return 1;
    }

    Circuit circuit;
    if (!loadNetlist(argv[1], circuit)) return 1;

    cout << "Loaded circuit from: " << argv[1] << "\n";
    cout << "Inputs: " << circuit.inputs.size()
         << "   Gates: " << circuit.gates.size()
         << "   Outputs: " << circuit.outputs.size() << "\n";

    printTruthTable(circuit);
    return 0;
}
