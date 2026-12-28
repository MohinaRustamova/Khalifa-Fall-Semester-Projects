# Classifying Peripheral Blood Cell Types

**COSC434 Introduction to Machine Learning · Group 2 · Project 5**

| Member | Part |
|---|---|
| Mohina Rustamova | Partner A: data cleaning, fixed split, hand-made features, classical models (SVM) |
| Fatima Almheiri | Partner B: CNNs (SmallCNN, ResNet18), Grad-CAM, learning curve, joint comparison |

We classify microscope images of single blood cells into 8 types (basophil, eosinophil, erythroblast,
immature granulocyte (IG), lymphocyte, monocyte, neutrophil, platelet). We compare hand-made features
with a classical classifier against two convolutional neural networks, investigate which cell types
get confused and why, and test how well the models transfer to images from another hospital.

**Key findings**

- Both CNNs beat the SVM on 2,562 test images: ResNet18 reached 0.992 macro-F1, SmallCNN 0.990 and the SVM 0.979. The two CNNs are statistically tied.
- Immature granulocytes and neutrophils are the hardest pair to separate, because they are neighbouring stages of one maturation process.
- Every model drops sharply on another hospital's images. SmallCNN holds up best (0.596 macro-F1) and the SVM collapses (0.099).

![Test-set confusion matrices for the SVM, SmallCNN and ResNet18](figures/confusion_matrices.png)

---

## 1. Repository contents

| File | Owner | What it does |
|---|---|---|
| `cosc434-group2-project5ml.ipynb` | Mohina | Data audit and de-duplication, **creates the fixed split**, baselines, feature extraction, classical model search, feature ablation, maturation-stage analysis, final SVM test, Raabin-WBC test |
| `cosc434-group2-project5dl.ipynb` | Fatima | SmallCNN and ResNet18 training, confusion analysis and Grad-CAM, learning curve, CNN Raabin-WBC test, **joint comparison of all three models** (McNemar test, error overlap) |
| `split_manifest.csv` | Mohina | The fixed train / validation / test split (17,074 rows: `path_rel, label, split, md5`). Both notebooks use this exact file |
| `COSC434_Group02_Project_5_slides.pdf` | Both | Presentation slides |
| `figures/` | Both | Figures used in this README, exported from the DL notebook |
| `README.md` | Both | This file |

The datasets are **not** included (see section 3).

---

## 2. Environment

Both notebooks were developed and run on **Kaggle Notebooks** (Python 3).

| Notebook | Hardware | Main libraries |
|---|---|---|
| Classical (ML) | Kaggle CPU (all cores, `n_jobs=-1`) | numpy, pandas, scikit-learn, scikit-image, joblib, Pillow, matplotlib |
| Deep learning (DL) | Kaggle GPU, NVIDIA Tesla T4 | PyTorch, torchvision, numpy, pandas, scikit-learn, scipy, Pillow, matplotlib |

All libraries are pre-installed on Kaggle; no `pip install` is needed there. To run locally, install:

```bash
pip install numpy pandas scikit-learn scikit-image joblib pillow matplotlib scipy torch torchvision
```

Versions recorded by the DL notebook (also saved in `results/summary_B.json`, key `env`):
Python 3.13, numpy 2.1.3, scikit-learn 1.6.1, PyTorch 2.11.0 (CUDA 12.8), GPU Tesla T4, 4 CPUs.

---

## 3. Data acquisition

We do not redistribute the images. Download them from the original sources:

**1. PBC dataset (Acevedo et al., 2020)**: main dataset, 8 classes, about 17,000 images from one hospital.
- Source: Mendeley Data, "A dataset for microscopic peripheral blood cell images for development of
  automatic recognition systems", DOI [10.17632/snkd93bnjr.1](https://doi.org/10.17632/snkd93bnjr.1). Licence CC BY 4.0.
- Unzip so that the 8 class folders (`basophil/ … platelet/`) sit inside `PBC_dataset_normal_DIB/`.
- On Kaggle we attached it as an input dataset; the notebooks find the folder automatically.

**2. Raabin-WBC (Kouzehkanan et al., 2022)**: optional extension, used only as an external test set.
- Source: https://raabindata.com (Kaggle mirror: `raabindata/raabin-wbc`). Follow the authors' terms of use and citation request.
- We use only the `TestA` folder and only the 5 classes both datasets share:
  basophil, eosinophil, lymphocyte, monocyte, neutrophil. Folder names map directly to our lower-case
  labels; no other classes are used.

Set these paths if you run outside Kaggle:

| Variable | Used by | Meaning |
|---|---|---|
| `DATA_DIR` | ML notebook | path to `PBC_dataset_normal_DIB` |
| `PBC_DIR` | DL notebook | same folder |
| `WORK_DIR` / `OUT_DIR` | ML / DL | where results are written (default `/kaggle/working`) |

---

## 4. Preprocessing and the fixed split

Done once, in the ML notebook (Cells 1–4):

1. **17,093** files in the download.
2. Removed **1** hidden non-image file (`neutrophil/.DS_169665.jpg`, a macOS leftover).
3. Computed an MD5 fingerprint of every file to find byte-identical images:
   - removed **16** extra copies of identical images that have the same label (one copy kept);
   - removed **2** images forming one identical pair filed under two different labels (eosinophil and neutrophil), because the correct label is unknown.
4. **17,074** clean images, split **stratified 70 / 15 / 15** with `random_state = 42`:
   **11,951 train · 2,561 validation · 2,562 test**.
5. Duplicates were removed **before** splitting, so no image appears in two splits (checked by an `assert`).
6. Written to `split_manifest.csv`. Both partners load this same file; its MD5 fingerprint is
   `bcb02b7b1d` (first 10 hex characters), printed by both notebooks.

Model-specific preprocessing:

- **Classical:** resize to 180 px; Otsu thresholding segments the cell (saturation channel) and the
  nucleus (green channel); 117 colour, texture (GLCM, LBP, edges) and shape features, plus 4
  nuclear-lobe features (121 in total); features standardised.
- **CNNs:** resize to 128 px (SmallCNN) or 224 px (ResNet18); normalise with ImageNet mean/std.
  Training images only get random horizontal/vertical flips, 90° rotations and mild colour jitter.
  Validation and test images are not augmented.

**Rule followed throughout:** every model and hyperparameter was chosen on the **validation** set.
The test set was used once, at the end.

---

## 5. How to reproduce the results

### Step 1: classical notebook (Mohina), Kaggle CPU

1. Attach the PBC dataset (and Raabin-WBC for the last cell).
2. Run all cells top to bottom. Cell 0 only lists the attached inputs.
3. Outputs written to `/kaggle/working/`:

| File | Content |
|---|---|
| `split_manifest.csv` | fixed split (Cell 4) |
| `features_all.pkl` and lobe-feature cache | cached features, so re-runs skip extraction |
| `preds_classical_test.npy`, `test_order.csv` | SVM test probabilities (2,562 × 8) and row order (Cell 17) |
| `summary_classical.json` | final SVM settings and test metrics (Cell 17) |
| `preds_classical_raabin.npy`, `raabin_order.csv`, `summary_raabin_classical.json` | Raabin-WBC test (Cell 19) |

4. Save the notebook version and publish its output as a Kaggle dataset (we called it
   `partnerA_for_kaggle`) so the DL notebook can read it.

### Step 2: deep learning notebook (Fatima), Kaggle GPU T4

1. Turn on the GPU (Settings → Accelerator → GPU T4).
2. Attach: the PBC dataset, Raabin-WBC, and Partner A's output dataset (`partnerA_for_kaggle`).
3. Run all cells top to bottom:

| Cell | What it does |
|---|---|
| 0–2 | find the data, load `split_manifest.csv` (no new split is made), print the split fingerprint |
| 1b | *optional*: copies finished model checkpoints from an earlier saved version so nothing is retrained |
| 3 | training loop, augmentation, helper functions |
| 4 | SmallCNN |
| 5 | ResNet18 (two-stage fine-tuning) |
| 6 | confusion matrices and Grad-CAM |
| 7 | learning curve (10 / 25 / 50 / 100 % of training images) |
| 8 | both CNNs on Raabin-WBC TestA |
| 9 | joint comparison: SVM vs SmallCNN vs ResNet18 on the same test images (McNemar test, error overlap) |

4. Outputs in `/kaggle/working/results/`: `ckpt_*.pt` (model weights), `history_*.csv`,
   `meta_*.json` (training time), `preds_*_test.npy`, `preds_*_raabin.npy`, `summary_B.json`,
   and the joint files `joint_results_test.csv`, `joint_per_class_f1.csv`, `joint_mcnemar.csv`,
   `joint_all_wrong.csv`, `joint_raabin.csv`, `joint_confusions.png`.

Finished models are reloaded from `results/` instead of retrained (`RETRAIN = False` in Cell 3).
Set `RETRAIN = True` to train from scratch. Setting the environment variable `QUICK_RUN=1` runs a
tiny smoke test in a few minutes to check the code works.

---

## 6. Experiment settings

| | Setting |
|---|---|
| Random seed | 42 everywhere (split, models, sampling) |
| Baselines | majority class; logistic regression on 24 colour-histogram numbers |
| Classical search | logistic regression, SVM, kNN, random forest, gradient boosting; tuned on validation |
| Final classical model | RBF SVM, C = 300, γ = 0.001, balanced class weights, 121 features |
| SmallCNN | 4 conv blocks, 1.18M parameters, 128 px, 25 epochs, AdamW (lr 2e-3, weight decay 1e-4), cosine schedule, batch 64 |
| ResNet18 | ImageNet-pretrained, 224 px; 3 epochs on the new head (lr 1e-3), then 12 epochs fine-tuning everything (lr 1e-4); AdamW, cosine schedule, batch 64 |
| Early stopping | on validation macro-F1, patience 5; best validation checkpoint kept |
| Learning curve | ResNet18 on 10 / 25 / 50 % stratified subsets of train (2 + 6 epochs); 100 % is the full model |
| Raabin-WBC | TestA, 5 shared classes, max 400 per class → 1,445 images; no retraining; prediction = highest of the 5 shared class outputs |
| Metrics | accuracy, macro precision / recall / F1, weighted F1, per-class F1; McNemar exact test for paired model comparisons |

### Approximate runtime

| Step | Hardware | Time |
|---|---|---|
| Feature extraction, 17,074 images | Kaggle CPU | ~10.3 min (+ ~3 min for the lobe features) |
| SmallCNN training | Kaggle Tesla T4 | ~31 min (1,876 s) |
| ResNet18 training | Kaggle Tesla T4 | stored in `results/meta_B_resnet18.json` (`train_seconds`) |
| Learning curve | Kaggle Tesla T4 | ~30–45 min |

---

## 7. Main results (test set, 2,562 images)

| Model | Accuracy | Macro-F1 | Errors |
|---|---|---|---|
| Colour baseline (validation) | 0.636 | 0.554 | n/a |
| SVM (RBF) | 0.979 | 0.979 | 53 |
| SmallCNN | 0.989 | 0.990 | 28 |
| ResNet18 | 0.991 | 0.992 | 24 |

- McNemar: SVM vs SmallCNN p = 0.002, SVM vs ResNet18 p = 0.0003 (both significant);
  SmallCNN vs ResNet18 p = 0.56 (not significant).
- Main two-way confusion for every model: IG ↔ neutrophil, concentrated at the maturation stages next to the
  label boundary (metamyelocyte and band). The SVM also labels 10 of 213 monocytes as IG.
- Raabin-WBC macro-F1 (5 classes): SVM 0.993 → 0.099, SmallCNN 0.998 → 0.596, ResNet18 0.999 → 0.538.

**Learning curve (ResNet18, validation macro-F1):** 0.964 with 10% of the training images, 0.980 with 25%, 0.984 with 50% and 0.991 with all of them.

![ResNet18 validation macro-F1 against number of training images](figures/learning_curve.png)

**Grad-CAM (ResNet18):** the heatmaps show where the model looked, for misclassified and correctly classified test images.

![Grad-CAM heatmaps for ResNet18 on test images](figures/gradcam_resnet18.png)

The full tables are written by the notebooks to `summary_classical.json`, `results/summary_B.json` and the `joint_*.csv` files.

---

## 8. Limitations

- One hospital for training; colour normalisation for other labs was not tested.
- One split and one seed, so no error bars.
- The PBC data has no patient IDs, so images of the same patient may appear in both train and test.
- The IG / neutrophil boundary is an annotation rule on a continuous maturation process; some errors may be label noise.

---

## 9. Pretrained resources and reused code

- **Pretrained weights:** ResNet18 ImageNet weights from torchvision (`ResNet18_Weights.DEFAULT`).
- **Libraries:** scikit-learn, scikit-image and PyTorch implementations were used as documented; no
  third-party model code was copied.

---

## 10. References

- Acevedo A, Merino A, Alférez S, Molina Á, Boldú L, Rodellar J. A dataset of microscopic peripheral blood cell images for development of automatic recognition systems. *Data in Brief* 30 (2020) 105474.
- Kouzehkanan ZM, Saghari S, Tavakoli S, et al. A large dataset of white blood cells containing cell locations and types, along with segmented nuclei and cytoplasm (Raabin-WBC). *Scientific Reports* 12 (2022) 1123.
- He K, Zhang X, Ren S, Sun J. Deep residual learning for image recognition. *CVPR* 2016.
- Selvaraju RR, et al. Grad-CAM: visual explanations from deep networks via gradient-based localization. *ICCV* 2017.
- McNemar Q. Note on the sampling error of the difference between correlated proportions or percentages. *Psychometrika* 12 (1947) 153–157.

[Back to all courses](../README.md)
