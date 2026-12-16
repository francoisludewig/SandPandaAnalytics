# Analyse des contacts (`-contacts`)

Lit les fichiers `Out/contactD_<n>.bin` (option `-ocv` de SandPanda) ou `Out/contactD_<n>.txt` (`-oc`)
et écrit les résultats dans `<simulation>/Contacts/`.

```
SandPandaAnalytics -d <simulation>/ -contacts            # + analyses existantes
SandPandaAnalytics -d <simulation>/ -only-contacts       # contacts seulement
    -first n -last n -step n   enregistrements analysés (défaut : tous)
    -dz x                      épaisseur des tranches en diamètres moyens (défaut 2)
    -rho x                     masse volumique des grains en kg/m³ (défaut 2500)
    -mu x                      frottement aux parois (défaut : lu dans Export/data.txt)
    -plot                      lance gnuplot sur les scripts générés
SandPandaAnalytics -d <simulation>/ -convert-contacts txt2bin|bin2txt
```

## Fichiers produits

Colonnes séparées par des tabulations, en-têtes en commentaire `#` (numéros de colonnes),
valeurs manquantes écrites `NaN` : lisibles directement par gnuplot.

| Fichier | Contenu |
|---|---|
| `global.dat` | une ligne par enregistrement : grandeurs globales |
| `profiles/profile_<n>.dat` | profil par tranche de l'enregistrement n |
| `profile_mean.dat` | profil moyen sur les enregistrements analysés + ajustement de Janssen |
| `force_distribution.dat` | P(f_n/⟨f_n⟩) des contacts grain-grain |
| `gnuplot/*.gp` | scripts ; `cd Contacts && gnuplot gnuplot/all.gp` → `figures/*.png` |

## Conventions et définitions

* Axe vertical z, gravité selon −z. Contraintes en Pa, **compression positive**.
  Forces : force exercée **sur le grain** (F_z > 0 vers le haut).
* Container : premier cône/cylindre (axe vertical, position suivie à chaque enregistrement,
  utile pour les taps) ou, à défaut, boîte formée par les plans.
* Parois : un contact est « fond » ou « couvercle » si |n_z| > 0,9 (selon que le point de contact
  est sous ou au-dessus du centre du grain), « latéral » sinon.
* Contacts périodiques et contacts avec des bodies : ignorés.
* **Surface libre** h : 99e centile de z + r des grains ayant au moins un contact.
* **Tranches** d'épaisseur dz alignées sur la surface libre (profondeur = h − z) ; une dernière
  tranche plus mince que dz/2 est fusionnée avec la précédente.
  Volume de tranche exact (tronc de cône) ; compacité φ par calottes sphériques exactes.

### Profils

* Contrainte entre les grains (Love–Weber, contacts grain-grain) :
  σ_ij = −(1/V) Σ_p Σ_c f_i^c (x^c − x^p)_j, sommée sur les grains dont le centre est dans la tranche.
  σ_rr, σ_θθ, σ_rz : composantes dans le repère cylindrique de chaque grain (axe du container).
  K = σ_rr/σ_zz, p = tr σ/3, q = √(3/2 s:s).
* σ_hydro(z) : poids des grains au-dessus du milieu de la tranche / section.
  **σ_zz/σ_hydro** : 1 hydrostatique, < 1 effet Janssen, > 1 effet inverse.
* Paroi latérale (contacts dont le point de contact est dans la tranche, aire latérale exacte) :
  σ_w = Σ|F·n| / A_lat ; **τ_w = Σ F_t,z / A_lat** (composante verticale de la force tangentielle).
  τ_w > 0 : la paroi retient les grains (Janssen) ; τ_w < 0 : elle les entraîne vers le bas (inverse).
  K_w = σ_w/σ_zz ; mobilisation τ_w/(μ σ_w).

### Grandeurs globales (`global.dat`)

* M_app/M = Σ F_z(fond) / (M g) ; η = F_z(paroi latérale) / F_z(toutes les parois) (sans densité).
  F_z latéral est décomposé en frottement (tangentiel) et composante normale (paroi inclinée d'un cône).
* Z_gg = 2N_gg/N ; Z* = coordinence moyenne des grains ayant au moins 2 contacts (parois comprises) ;
  x_rattlers = fraction de grains ayant moins de 2 contacts.
* Contrainte globale sur le volume du container jusqu'à h : p, q, q/p, ζ = (σ_zz − (σ_xx+σ_yy)/2)/p.
* Anisotropie de structure : F = ⟨n⊗n⟩, φ = 15/2 (F − I/3), a_c = √(2/3 φ:φ), a_c^z = φ_zz.
  Anisotropie des forces normales : a_n^z = 15/2 (χ_zz − 1/3) − a_c^z avec χ = Σ f_n n⊗n / Σ f_n.
* Réseau fort : contacts f_n > ⟨f_n⟩ ; part de contrainte portée = Σ_fort f_n ℓ / Σ f_n ℓ.
* Glissement : fraction de contacts non collés (Stick = 0) ; μ_eff = Σ τ_w / Σ σ_w (frottement mobilisé).
* **Janssen** : σ_zz(prof) = σ_∞ (1 − e^(−prof/λ)), ajusté sur les tranches complètes sauf la plus
  profonde. K_J = A/(P μ λ) avec μ = μ_eff (col. 32) ou μ de data.txt / `-mu` (col. 33).
  λ = NaN si aucune saturation n'est visible (profil quasi hydrostatique).
