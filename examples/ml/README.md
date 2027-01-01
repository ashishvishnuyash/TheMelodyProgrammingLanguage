# Machine learning in Melody

Run these commands from the project or extracted package root. On Linux replace `.\build\melody.exe` with `./build/melody`. All learning, numerical operations, preprocessing and prediction in this directory use [Melody source](../../lib/ml). The runtime supplies basic arithmetic, math functions, containers and file I/O. Training works offline. No Python, model download, service, or GPU is required.

## Start with a tiny neural network

```powershell
.\build\melody.exe run examples/ml/tensor.mdy
```

The network initializes its own weights from a seed. It learns the four XOR examples with a tanh hidden layer, a sigmoid output and backpropagation. It saves the weights and preprocessing parameters in `build/xor.json`, reloads them and checks for `[0, 1, 1, 0]`. This demonstrates learning on the training set. Use held-out examples to assess generalization.

## Train from a table and reuse the result

```powershell
.\build\melody.exe run examples/ml/analytics.mdy --csv examples/ml/classification.csv --features length,width --target label --model logistic --out build/flowers.json
.\build\melody.exe run examples/ml/predict.mdy --weights build/flowers.json --csv examples/ml/classification.csv
```

Change the CSV path, feature names, target and model to match your project. The second command starts a new process and needs only the saved file and a CSV with the named feature columns. It uses their order from the model. Use a different output path to keep each experiment. Reusing a path overwrites its contents.

The trainer drops rows with empty required cells. Its seeded split sets aside about a quarter of the complete rows. It learns means and standard deviations from the training rows only. The supplied 12-row examples have just three held-out observations. For larger projects check for leakage and class balance, then choose a split appropriate to the data.

| Task | Model | Target | Settings |
| --- | --- | --- | --- |
| Regression | `linear` | Numeric | `epochs`, `rate`, `l2` |
| Binary classification | `logistic` | 0 or 1 | `epochs`, `rate`, `l2` |
| Binary neural network | `network` | 0 or 1 | `hidden`, `epochs`, `rate`, `seed` |
| One-vs-rest classification | `multiclass` | Class names | `epochs`, `rate`, `l2` |
| Clustering | `ml.cluster` in a script | Unlabelled rows | `k`, `epochs` |

## Use the library in another program

```text
let ml = import("ml")
let x = [[1,2], [2,1], [9,8], [8,9]]
let model = ml.fit("logistic", x, [0,0,1,1], {"epochs":100})
print(ml.predict(model, [[2,2],[9,9]]))
let groups = ml.cluster(x, {"k":2})
print(ml.predict(groups, x))
```

Copy the supplied `lib` directory into a project and run from its root. Use `import("table")` for CSV reading, filtering, grouping, column extraction, numeric conversion and summary statistics. Use `ml.matrix` for transpose, dot products and matrix multiplication. `ml.text` builds a vocabulary and counts tokens. Fit the vocabulary on training text and keep it with your weights.

- [custom.mdy](custom.mdy) registers a nearest-neighbor classifier with `ml.register(name, train, predict)`. Training receives standardized rows, raw labels and options. Return JSON-compatible state. Prediction receives the state and one standardized row. Register the same functions before using a saved custom model in a fresh process.
- [autograd.mdy](autograd.mdy) defines a loss and calls `ml.autograd.minimize`. A new computation graph tracks scalar operations at every step. Gradients accumulate in reverse order, including when several expressions share an input.
- [agent.mdy](agent.mdy) learns two text intents and uses them to choose between two tools. It can only choose among those intents.
- [train.mdy](train.mdy) calculates a simple line of best fit directly.

These are interpreted CPU algorithms for small in-memory datasets. The model format `melody.ml/1` stores data as JSON. It has no loader for third-party checkpoints. Use finite inputs, keep training and prediction schemas consistent, and start with a small learning rate.
