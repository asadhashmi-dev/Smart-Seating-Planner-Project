
// seq vs par find speedup

// #include <stdio.h>
// #include <omp.h>

// int main(void)
// {
//     long N = 100000000;
//     long sum = 0;

//     // Sequential: ek hi thread
//     double t = omp_get_wtime();
//     for (long i = 1; i <= N; i++)
//     {
//         sum += i;
//     }
//     double seqTime = omp_get_wtime() - t;
//     printf("Sequential sum = %ld  time = %.6f s\n", sum, seqTime);

//     // Parallel: saaray threads
//     sum = 0;
//     t = omp_get_wtime();
//     #pragma omp parallel for reduction(+:sum)
//     for (long i = 1; i <= N; i++)
//     {
//         sum += i;
//     }
//     double parTime = omp_get_wtime() - t;
//     printf("Parallel   sum = %ld  time = %.6f s\n", sum, parTime);

//     printf("Speedup = %.2f\n", seqTime / parTime);


    // print therads

    // #pragma omp parallel
    // {
    //     printf("hello threads %d of %d\n", omp_get_thread_num(), omp_get_num_threads());
    // }

//     return 0;
// }


// speedup, efficeny

// #include <stdio.h>
// #include <omp.h>

// int main(void)
// {
//     long N = 500000000;
//     double sum = 0;

//     // Pehle sequential time, ye base hai
//     double t = omp_get_wtime();
//     for (long i = 1; i <= N; i++)
//     {
//         sum += 1.0 / (i + 1);
//     }
//     double seqTime = omp_get_wtime() - t;
//     printf("Sequential sum = %.8f  time = %.6f s\n", sum, seqTime);

//     int threadCounts[] = {1, 2, 4};

//     for (int k = 0; k < 3; k++)
//     {
//         int threads = threadCounts[k];
//         omp_set_num_threads(threads);

//         sum = 0;
//         t = omp_get_wtime();
//         #pragma omp parallel for reduction(+:sum)
//         for (long i = 1; i <= N; i++)
//         {
//             sum += 1.0 / (i + 1);
//         }
//         double parTime = omp_get_wtime() - t;

//         double speedup = seqTime / parTime;
//         double efficiency = speedup / threads * 100;

//         printf("Threads = %d  sum = %.8f  time = %.6f s  speedup = %.2f  efficiency = %.0f%%\n",
//                threads, sum, parTime, speedup, efficiency);
//     }

//     return 0;
// }


//  Scheduling task

// #include <stdio.h>
// #include <omp.h>

// void work(long n)
// {
//     volatile double x = 0;
//     for (long i = 0; i < n; i++)
//     {
//         x += i * 0.000001;
//     }
// }

// int main(void)
// {
//     omp_set_num_threads(4);
//     double t;

//     t = omp_get_wtime();
//     #pragma omp parallel for schedule(static)
//     for (int i = 0; i < 40; i++)
//     {
//         work((i + 1) * 300000L);
//     }
//     printf("static   time = %.6f s\n", omp_get_wtime() - t);

//     t = omp_get_wtime();
//     #pragma omp parallel for schedule(dynamic,1)
//     for (int i = 0; i < 40; i++)
//     {
//         work((i + 1) * 300000L);
//     }
//     printf("dynamic  time = %.6f s\n", omp_get_wtime() - t);

//     t = omp_get_wtime();
//     #pragma omp parallel for schedule(guided)
//     for (int i = 0; i < 40; i++)
//     {
//         work((i + 1) * 300000L);
//     }
//     printf("guided   time = %.6f s\n", omp_get_wtime() - t);

//     return 0;
// }


// Data sharing aur reduction
// #include <stdio.h>
// #include <omp.h>

// int main(void)
// {
//     int N = 1000000;
//     double sum = 0;
//     double min = 1e30;
//     double max = -1e30;
//     long above = 0;
//     double threshold = 250.0;

//     #pragma omp parallel for default(none) shared(N, threshold) reduction(+:sum) reduction(min:min) reduction(max:max) reduction(+:above)
//     for (int i = 0; i < N; i++)
//     {
//         double x = (i % 1000) * 0.5;
//         sum += x;
//         if (x < min) min = x;
//         if (x > max) max = x;
//         if (x > threshold) above++;
//     }

//     printf("sum = %.2f\n", sum);
//     printf("min = %.2f\n", min);
//     printf("max = %.2f\n", max);
//     printf("average = %.2f\n", sum / N);
//     printf("above 250 = %ld\n", above);

//     return 0;
// }


// sections aur tasks.
#include <stdio.h>
#include <omp.h>

long f(int m)
{
    long s = 0;
    for (long i = 0; i < 30000000L; i++)
    {
        s += i % m;
    }
    return s;
}

int main(void)
{
    long a = 0, b = 0, c = 0, d = 0;
    double t;

    // Sequential: chaaron kaam ek ke baad ek
    t = omp_get_wtime();
    a = f(7);
    b = f(11);
    c = f(13);
    d = f(17);
    printf("sequential  %ld %ld %ld %ld  time = %.6f s\n",
           a, b, c, d, omp_get_wtime() - t);

    // Sections: har section ek alag kaam
    t = omp_get_wtime();
    #pragma omp parallel sections
    {
        #pragma omp section
        a = f(7);

        #pragma omp section
        b = f(11);

        #pragma omp section
        c = f(13);

        #pragma omp section
        d = f(17);
    }
    printf("sections    %ld %ld %ld %ld  time = %.6f s\n",
           a, b, c, d, omp_get_wtime() - t);

    // Tasks: ek thread kaam banata hai, baqi karte hain
    t = omp_get_wtime();
    #pragma omp parallel
    #pragma omp single
    {
        #pragma omp task shared(a)
        a = f(7);

        #pragma omp task shared(b)
        b = f(11);

        #pragma omp task shared(c)
        c = f(13);

        #pragma omp task shared(d)
        d = f(17);

        #pragma omp taskwait
    }
    printf("tasks       %ld %ld %ld %ld  time = %.6f s\n",
           a, b, c, d, omp_get_wtime() - t);

    return 0;
}