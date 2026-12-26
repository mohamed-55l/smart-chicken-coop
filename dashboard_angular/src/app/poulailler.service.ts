import { Injectable, signal } from '@angular/core';
import { initializeApp } from 'firebase/app';
import {
  DataSnapshot,
  getDatabase,
  limitToLast,
  onValue,
  query,
  ref,
  update,
} from 'firebase/database';
import { FIREBASE_CONFIG, HISTORIQUE_POINTS } from './firebase.config';

// ================= TYPES =================
// Ils correspondent exactement aux noeuds ecrits par gateway_pc/main.py.

export type CapteurKey = 'temperature' | 'humidite' | 'lumiere' | 'eau';
export const CAPTEURS: CapteurKey[] = ['temperature', 'humidite', 'lumiere', 'eau'];

export interface Mesure {
  valeur: number;
  date: Date;
}

export type Mode = 'AUTO' | 'MANUEL';
export type Porte = 'OPEN' | 'CLOSE';
export type OnOff = 'ON' | 'OFF';

export interface Alarmes {
  temperature_elevee: boolean;
  temperature_critique: boolean;
  humidite_elevee: boolean;
  eau_faible: boolean;
}

/** etat/ : ce que les actionneurs font reellement (ecrit par Python). */
export interface Etat {
  mode: Mode;
  porte: Porte | null;
  ventilo: OnOff | null;
  led: string | null;
  buzzer: OnOff | null;
  alarmes: Alarmes;
  date: Date | null;
}

/** controle/ : ce que l'utilisateur demande (ecrit par Angular). */
export interface Controle {
  mode: Mode;
  porte: Porte;
  ventilo: OnOff;
}

type Historique = Record<CapteurKey, Mesure[]>;

// ================= SERVICE =================
// Un seul endroit qui parle a Firebase. Les composants lisent les signals.
//
//   capteurs/    -> derniere valeur (temps reel)
//   historique/  -> 60 dernieres mesures par capteur (graphiques)
//   etat/        -> etat reel des actionneurs + alarmes
//   controle/    -> commandes manuelles (seul noeud ecrit par Angular)

@Injectable({ providedIn: 'root' })
export class PoulaillerService {
  private readonly db = getDatabase(initializeApp(FIREBASE_CONFIG));

  readonly connecte = signal(false);
  readonly erreur = signal<string | null>(null);
  readonly capteurs = signal<Partial<Record<CapteurKey, Mesure>>>({});
  readonly dernierAcquittement = signal<Date | null>(null);
  readonly etat = signal<Etat | null>(null);
  readonly controle = signal<Controle | null>(null);
  readonly historique = signal<Historique>({
    temperature: [],
    humidite: [],
    lumiere: [],
    eau: [],
  });

  /** Heure actuelle, rafraichie chaque seconde (pour "il y a X s"). */
  readonly maintenant = signal(Date.now());

  constructor() {
    setInterval(() => this.maintenant.set(Date.now()), 1000);

    // Connexion a Firebase (noeud special fourni par Firebase)
    onValue(ref(this.db, '.info/connected'), (s) => this.connecte.set(s.val() === true));

    // Dernieres valeurs
    onValue(
      ref(this.db, 'capteurs'),
      (s) => {
        const raw = s.val() ?? {};
        const result: Partial<Record<CapteurKey, Mesure>> = {};
        for (const key of CAPTEURS) {
          const mesure = lireMesure(raw[key], key);
          if (mesure) result[key] = mesure;
        }
        this.capteurs.set(result);

        const ack = raw['alerte'];
        this.dernierAcquittement.set(ack?.date ? new Date(ack.date) : null);
      },
      (e) => this.erreur.set(e.message),
    );

    // Etat reel des actionneurs
    onValue(
      ref(this.db, 'etat'),
      (s) => this.etat.set(lireEtat(s.val())),
      (e) => this.erreur.set(e.message),
    );

    // Commande manuelle actuelle
    onValue(
      ref(this.db, 'controle'),
      (s) => this.controle.set(lireControle(s.val())),
      (e) => this.erreur.set(e.message),
    );

    // Historique : seulement les N derniers points de chaque capteur
    for (const key of CAPTEURS) {
      onValue(
        query(ref(this.db, `historique/${key}`), limitToLast(HISTORIQUE_POINTS)),
        (s) => this.historique.update((h) => ({ ...h, [key]: lireHistorique(s, key) })),
        (e) => this.erreur.set(e.message),
      );
    }
  }

  /** Ecrit dans controle/ (Python applique la commande en ~2 s). */
  async envoyerControle(changes: Partial<Controle>): Promise<void> {
    await update(ref(this.db, 'controle'), changes);
  }
}

// ================= LECTURE / VALIDATION =================
// Firebase renvoie du JSON brut : on verifie chaque champ.

function lireMesure(raw: any, key: CapteurKey): Mesure | null {
  const valeur = Number(raw?.valeur?.[key]);
  const date = raw?.date ? new Date(raw.date) : null;
  if (!Number.isFinite(valeur) || !date || isNaN(date.getTime())) return null;
  return { valeur, date };
}

function lireHistorique(s: DataSnapshot, key: CapteurKey): Mesure[] {
  const points: Mesure[] = [];
  s.forEach((child) => {
    const mesure = lireMesure(child.val(), key);
    if (mesure) points.push(mesure);
  });
  return points;
}

function lireEtat(raw: any): Etat | null {
  if (!raw) return null;
  const a = raw.alarmes ?? {};
  return {
    mode: raw.mode === 'MANUEL' ? 'MANUEL' : 'AUTO',
    porte: raw.porte === 'OPEN' || raw.porte === 'CLOSE' ? raw.porte : null,
    ventilo: raw.ventilo === 'ON' || raw.ventilo === 'OFF' ? raw.ventilo : null,
    led: typeof raw.led === 'string' ? raw.led : null,
    buzzer: raw.buzzer === 'ON' || raw.buzzer === 'OFF' ? raw.buzzer : null,
    alarmes: {
      temperature_elevee: a.temperature_elevee === true,
      temperature_critique: a.temperature_critique === true,
      humidite_elevee: a.humidite_elevee === true,
      eau_faible: a.eau_faible === true,
    },
    date: raw.date ? new Date(raw.date) : null,
  };
}

function lireControle(raw: any): Controle | null {
  if (!raw) return null;
  return {
    mode: raw.mode === 'MANUEL' ? 'MANUEL' : 'AUTO',
    porte: raw.porte === 'OPEN' ? 'OPEN' : 'CLOSE',
    ventilo: raw.ventilo === 'ON' ? 'ON' : 'OFF',
  };
}
