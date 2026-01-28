/* ============================================
   DataForgeX Landing Page - Particle Animation
   Data Forensics Theme: Binary/Hex Data Flow
   ============================================ */

class ParticleSystem {
    constructor() {
        this.canvas = document.getElementById('particle-canvas');
        this.ctx = this.canvas.getContext('2d');
        this.particles = [];
        this.dataStreams = [];
        this.hexChars = '0123456789ABCDEF';
        this.binaryChars = '01';
        this.mouse = { x: null, y: null, radius: 150 };

        this.init();
        this.animate();
        this.setupEvents();
    }

    init() {
        this.resize();
        this.createParticles();
        this.createDataStreams();
    }

    resize() {
        this.canvas.width = window.innerWidth;
        this.canvas.height = window.innerHeight;
    }

    setupEvents() {
        window.addEventListener('resize', () => {
            this.resize();
            this.particles = [];
            this.dataStreams = [];
            this.createParticles();
            this.createDataStreams();
        });

        window.addEventListener('mousemove', (e) => {
            this.mouse.x = e.clientX;
            this.mouse.y = e.clientY;
        });

        window.addEventListener('mouseout', () => {
            this.mouse.x = null;
            this.mouse.y = null;
        });
    }

    createParticles() {
        const numParticles = Math.floor((this.canvas.width * this.canvas.height) / 15000);

        for (let i = 0; i < numParticles; i++) {
            this.particles.push(new Particle(this.canvas, this.hexChars));
        }
    }

    createDataStreams() {
        const numStreams = Math.floor(this.canvas.width / 100);

        for (let i = 0; i < numStreams; i++) {
            this.dataStreams.push(new DataStream(this.canvas, this.binaryChars, i));
        }
    }

    drawConnections() {
        for (let i = 0; i < this.particles.length; i++) {
            for (let j = i + 1; j < this.particles.length; j++) {
                const dx = this.particles[i].x - this.particles[j].x;
                const dy = this.particles[i].y - this.particles[j].y;
                const dist = Math.sqrt(dx * dx + dy * dy);

                if (dist < 120) {
                    const opacity = (1 - dist / 120) * 0.15;
                    this.ctx.beginPath();
                    this.ctx.strokeStyle = `rgba(20, 184, 166, ${opacity})`;
                    this.ctx.lineWidth = 1;
                    this.ctx.moveTo(this.particles[i].x, this.particles[i].y);
                    this.ctx.lineTo(this.particles[j].x, this.particles[j].y);
                    this.ctx.stroke();
                }
            }
        }
    }

    animate() {
        this.ctx.fillStyle = 'rgba(10, 10, 15, 0.1)';
        this.ctx.fillRect(0, 0, this.canvas.width, this.canvas.height);

        // Draw data streams (background)
        this.dataStreams.forEach(stream => {
            stream.update();
            stream.draw(this.ctx);
        });

        // Draw connections
        this.drawConnections();

        // Draw and update particles
        this.particles.forEach(particle => {
            particle.update(this.mouse);
            particle.draw(this.ctx);
        });

        // Draw sphere outline in hero section
        this.drawDataSphere();

        requestAnimationFrame(() => this.animate());
    }

    drawDataSphere() {
        const heroSection = document.getElementById('hero');
        if (!heroSection) return;

        const rect = heroSection.getBoundingClientRect();
        if (rect.bottom < 0 || rect.top > window.innerHeight) return;

        const centerX = this.canvas.width * 0.75;
        const centerY = this.canvas.height * 0.45;
        const radius = Math.min(this.canvas.width, this.canvas.height) * 0.22;

        // Draw sphere glow
        const gradient = this.ctx.createRadialGradient(centerX, centerY, 0, centerX, centerY, radius);
        gradient.addColorStop(0, 'rgba(20, 184, 166, 0.05)');
        gradient.addColorStop(0.5, 'rgba(20, 184, 166, 0.02)');
        gradient.addColorStop(1, 'transparent');

        this.ctx.beginPath();
        this.ctx.arc(centerX, centerY, radius, 0, Math.PI * 2);
        this.ctx.fillStyle = gradient;
        this.ctx.fill();

        // Draw sphere particles
        const time = Date.now() * 0.001;
        const numDots = 200;

        for (let i = 0; i < numDots; i++) {
            const phi = Math.acos(-1 + (2 * i) / numDots);
            const theta = Math.sqrt(numDots * Math.PI) * phi + time * 0.3;

            const x = centerX + radius * Math.cos(theta) * Math.sin(phi);
            const y = centerY + radius * Math.sin(theta) * Math.sin(phi);
            const z = Math.cos(phi);

            const size = (z + 1) * 1.5 + 0.5;
            const opacity = (z + 1) * 0.4 + 0.1;

            this.ctx.beginPath();
            this.ctx.arc(x, y, size, 0, Math.PI * 2);
            this.ctx.fillStyle = `rgba(20, 184, 166, ${opacity})`;
            this.ctx.fill();
        }

        // Draw outer ring
        this.ctx.beginPath();
        this.ctx.arc(centerX, centerY, radius + 10, 0, Math.PI * 2);
        this.ctx.strokeStyle = 'rgba(20, 184, 166, 0.3)';
        this.ctx.lineWidth = 1;
        this.ctx.stroke();

        // Draw data flow lines around sphere
        for (let i = 0; i < 6; i++) {
            const angle = (time * 0.5 + i * Math.PI / 3) % (Math.PI * 2);
            const x1 = centerX + (radius + 20) * Math.cos(angle);
            const y1 = centerY + (radius + 20) * Math.sin(angle);
            const x2 = centerX + (radius + 60) * Math.cos(angle);
            const y2 = centerY + (radius + 60) * Math.sin(angle);

            const lineGradient = this.ctx.createLinearGradient(x1, y1, x2, y2);
            lineGradient.addColorStop(0, 'rgba(20, 184, 166, 0.5)');
            lineGradient.addColorStop(1, 'transparent');

            this.ctx.beginPath();
            this.ctx.moveTo(x1, y1);
            this.ctx.lineTo(x2, y2);
            this.ctx.strokeStyle = lineGradient;
            this.ctx.lineWidth = 2;
            this.ctx.stroke();
        }
    }
}

class Particle {
    constructor(canvas, hexChars) {
        this.canvas = canvas;
        this.hexChars = hexChars;
        this.reset();
    }

    reset() {
        this.x = Math.random() * this.canvas.width;
        this.y = Math.random() * this.canvas.height;
        this.size = Math.random() * 2 + 1;
        this.speedX = (Math.random() - 0.5) * 0.5;
        this.speedY = (Math.random() - 0.5) * 0.5;
        this.opacity = Math.random() * 0.5 + 0.1;
        this.char = this.hexChars[Math.floor(Math.random() * this.hexChars.length)];
        this.showChar = Math.random() > 0.7;
        this.pulseSpeed = Math.random() * 0.02 + 0.01;
        this.pulseOffset = Math.random() * Math.PI * 2;
    }

    update(mouse) {
        this.x += this.speedX;
        this.y += this.speedY;

        // Mouse interaction
        if (mouse.x !== null && mouse.y !== null) {
            const dx = this.x - mouse.x;
            const dy = this.y - mouse.y;
            const dist = Math.sqrt(dx * dx + dy * dy);

            if (dist < mouse.radius) {
                const force = (mouse.radius - dist) / mouse.radius;
                this.x += dx * force * 0.02;
                this.y += dy * force * 0.02;
            }
        }

        // Wrap around edges
        if (this.x < 0) this.x = this.canvas.width;
        if (this.x > this.canvas.width) this.x = 0;
        if (this.y < 0) this.y = this.canvas.height;
        if (this.y > this.canvas.height) this.y = 0;

        // Pulse opacity
        this.opacity = 0.2 + Math.sin(Date.now() * this.pulseSpeed + this.pulseOffset) * 0.15;
    }

    draw(ctx) {
        if (this.showChar) {
            ctx.font = `${this.size * 6}px 'JetBrains Mono', monospace`;
            ctx.fillStyle = `rgba(20, 184, 166, ${this.opacity * 0.6})`;
            ctx.fillText(this.char, this.x, this.y);
        } else {
            ctx.beginPath();
            ctx.arc(this.x, this.y, this.size, 0, Math.PI * 2);
            ctx.fillStyle = `rgba(20, 184, 166, ${this.opacity})`;
            ctx.fill();
        }
    }
}

class DataStream {
    constructor(canvas, binaryChars, index) {
        this.canvas = canvas;
        this.binaryChars = binaryChars;
        this.x = (index * 100) + Math.random() * 50;
        this.chars = [];
        this.speed = Math.random() * 1 + 0.5;
        this.createChars();
    }

    createChars() {
        const numChars = Math.floor(Math.random() * 15) + 5;
        const startY = Math.random() * this.canvas.height;

        for (let i = 0; i < numChars; i++) {
            this.chars.push({
                char: this.binaryChars[Math.floor(Math.random() * this.binaryChars.length)],
                y: startY + i * 18,
                opacity: 1 - (i / numChars)
            });
        }
    }

    update() {
        this.chars.forEach((c, i) => {
            c.y += this.speed;
            if (c.y > this.canvas.height) {
                c.y = -20;
                c.char = this.binaryChars[Math.floor(Math.random() * this.binaryChars.length)];
            }
        });
    }

    draw(ctx) {
        this.chars.forEach(c => {
            ctx.font = "12px 'JetBrains Mono', monospace";
            ctx.fillStyle = `rgba(20, 184, 166, ${c.opacity * 0.15})`;
            ctx.fillText(c.char, this.x, c.y);
        });
    }
}

// Initialize on DOM load
document.addEventListener('DOMContentLoaded', () => {
    new ParticleSystem();

    // Smooth scroll for nav links
    document.querySelectorAll('a[href^="#"]').forEach(anchor => {
        anchor.addEventListener('click', function (e) {
            e.preventDefault();
            const target = document.querySelector(this.getAttribute('href'));
            if (target) {
                target.scrollIntoView({ behavior: 'smooth', block: 'start' });
            }
        });
    });

    // Navbar scroll effect
    let lastScroll = 0;
    window.addEventListener('scroll', () => {
        const navbar = document.getElementById('navbar');
        const currentScroll = window.pageYOffset;

        if (currentScroll > 100) {
            navbar.style.background = 'rgba(10, 10, 15, 0.95)';
            navbar.style.borderBottomColor = 'rgba(20, 184, 166, 0.1)';
        } else {
            navbar.style.background = 'rgba(10, 10, 15, 0.8)';
            navbar.style.borderBottomColor = 'rgba(255, 255, 255, 0.05)';
        }

        lastScroll = currentScroll;
    });

    // Intersection Observer for scroll animations
    const observerOptions = {
        threshold: 0.1,
        rootMargin: '0px 0px -50px 0px'
    };

    const observer = new IntersectionObserver((entries) => {
        entries.forEach(entry => {
            if (entry.isIntersecting) {
                entry.target.style.opacity = '1';
                entry.target.style.transform = 'translateY(0)';
            }
        });
    }, observerOptions);

    // Observe cards for animation
    document.querySelectorAll('.about-card, .feature-card, .tech-card, .team-card, .usage-step').forEach(el => {
        el.style.opacity = '0';
        el.style.transform = 'translateY(30px)';
        el.style.transition = 'opacity 0.6s ease, transform 0.6s ease';
        observer.observe(el);
    });
});

// Copy code function
function copyCode(btn) {
    const codeBlock = btn.parentElement;
    const code = codeBlock.querySelector('code').textContent;

    navigator.clipboard.writeText(code).then(() => {
        btn.innerHTML = '<i class="fas fa-check"></i>';
        btn.classList.add('copied');

        setTimeout(() => {
            btn.innerHTML = '<i class="fas fa-copy"></i>';
            btn.classList.remove('copied');
        }, 2000);
    }).catch(err => {
        console.error('Failed to copy:', err);
    });
}
