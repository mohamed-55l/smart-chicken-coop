import { Component, computed, inject } from '@angular/core';
import { Alertes } from './alertes/alertes';
import { CartesCapteurs } from './cartes-capteurs/cartes-capteurs';
import { ControleManuel } from './controle-manuel/controle-manuel';
import { Graphique } from './graphique/graphique';
import { PoulaillerService } from './poulailler.service';

@Component({
  selector: 'app-root',
  imports: [CartesCapteurs, Alertes, ControleManuel, Graphique],
  templateUrl: './app.html',
})
export class App {
  private readonly service = inject(PoulaillerService);
  protected readonly connecte = this.service.connecte;
  protected readonly erreur = this.service.erreur;
  protected readonly mode = computed(() => this.service.etat()?.mode ?? null);
}
