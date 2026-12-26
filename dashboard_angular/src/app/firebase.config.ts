// Configuration Firebase Realtime Database.
// Seule l'URL de la base est necessaire pour lire/ecrire (regles de test).
export const FIREBASE_CONFIG = {
  databaseURL: 'https://poulailler-iot-default-rtdb.europe-west1.firebasedatabase.app',
};

// Nombre de points affiches dans chaque graphique
// (historique/ = 1 mesure par minute => 60 points = 1 heure).
export const HISTORIQUE_POINTS = 60;

// Au-dela de ce delai sans nouvelle mesure, le capteur est signale "hors ligne".
export const DELAI_HORS_LIGNE_MS = 30_000;
