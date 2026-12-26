import {
  Component,
  DestroyRef,
  ElementRef,
  afterNextRender,
  computed,
  effect,
  inject,
  input,
  viewChild,
} from '@angular/core';
import { Chart, registerables } from 'chart.js';
import { CapteurKey, PoulaillerService } from '../poulailler.service';

Chart.register(...registerables);

// Un graphique (Chart.js) pour un capteur, alimente par historique/
@Component({
  selector: 'app-graphique',
  template: `
    <article class="panneau graphique">
      <h3>{{ titre() }}</h3>
      @if (nbPoints() === 0) {
        <p class="discret">Pas encore d'historique.</p>
      }
      <div class="zone-graphique"><canvas #canvas></canvas></div>
    </article>
  `,
})
export class Graphique {
  readonly capteur = input.required<CapteurKey>();
  readonly titre = input.required<string>();
  readonly unite = input('');
  readonly couleur = input('#2f7ed8');

  private readonly service = inject(PoulaillerService);
  private readonly canvas = viewChild.required<ElementRef<HTMLCanvasElement>>('canvas');
  private chart: Chart | null = null;

  private readonly points = computed(() => this.service.historique()[this.capteur()]);
  protected readonly nbPoints = computed(() => this.points().length);

  constructor() {
    afterNextRender(() => {
      this.chart = new Chart(this.canvas().nativeElement, {
        type: 'line',
        data: {
          labels: [],
          datasets: [
            {
              label: this.unite(),
              data: [],
              borderColor: this.couleur(),
              backgroundColor: this.couleur() + '22',
              fill: true,
              tension: 0.3,
              pointRadius: 0,
              borderWidth: 2,
            },
          ],
        },
        options: {
          responsive: true,
          maintainAspectRatio: false,
          animation: false,
          plugins: { legend: { display: false } },
          scales: { x: { ticks: { maxTicksLimit: 6 } } },
        },
      });
      this.majGraphique();
    });

    // Redessine a chaque nouvelle donnee de historique/
    effect(() => {
      this.points();
      this.majGraphique();
    });

    inject(DestroyRef).onDestroy(() => this.chart?.destroy());
  }

  private majGraphique(): void {
    if (!this.chart) return;
    const pts = this.points();
    this.chart.data.labels = pts.map((p) =>
      p.date.toLocaleTimeString('fr-FR', { hour: '2-digit', minute: '2-digit' }),
    );
    this.chart.data.datasets[0].data = pts.map((p) => p.valeur);
    this.chart.update();
  }
}
