#include "ImageMatching.h"
#include <string.h>
#include <cmath>
#include "ipsutility.h"
#include "ips.h"
#include "xmlutil.h"
//#include "RpcCore.h"
#include "gdal_priv.h"
#include "LSMatch.h"
//#include "Matrix.h"
#include<windows.h>


#define  K 0.04
#define PI 3.1415926535898
#define isnan(x) ((x) != (x))

CImageMatching::CImageMatching(void)
{
}

CImageMatching::~CImageMatching(void)
{
}


bool CImageMatching::DoMatch(string strOrderXml)
{
	bool bret=false;


	SetAnalysisPara(3.0,11);


	m_strInputImg="";
	m_strReferImg="";

	m_strOutPath="";

	m_sizeX=256;
	m_sizeY=256;
	m_nCoef =0.9;
	m_nCorWinX =17;
	m_nCorWinY=17;
	m_nLineDistance =0;
	m_nSampleDistance=0;
	m_nSearchRow=2;
	m_nSearchCol =2;
	m_ninterval =0;
	m_bcheck = 1;
	//m_xcnt,m_ycnt;

	//m_nSampleSegment = 0;
	//m_nSampleSegNo =0;

	TiXmlDocument *xmldoc = new TiXmlDocument(strOrderXml.c_str());
	bool bload = xmldoc->LoadFile();
	if (!bload)
	{
		printf("[error] load report xml error!\n");
		return false;
	}

	TiXmlElement *root = xmldoc->RootElement();
	

	TiXmlElement *input = root->FirstChildElement("input");
	if (input == NULL)
		return false;

	m_strInputImgPathName =  _xmlpf::read_element(input, "imageFilePath");
	//m_strInputImg = _xmlpf::read_element(input, "imageFile");
	//m_strReferImg = _xmlpf::read_element(input, "refImageFile");


	TiXmlElement *params = root->FirstChildElement("params");
	if (params == NULL)
		return false;

	m_nImageNum =  Convert::getInt(_xmlpf::read_element(params, "imageNum"));;
	m_nFirstNum =  Convert::getInt(_xmlpf::read_element(params, "firstNum"));;

	m_sizeX = Convert::getInt(_xmlpf::read_element(params, "rasterIOSizeX"));
	m_sizeY = Convert::getInt(_xmlpf::read_element(params, "rasterIOSizeY"));

	m_strSubpix = _xmlpf::read_element(params, "subPixelMatchMethod");
	m_nCorWinX = Convert::getInt(_xmlpf::read_element(params, "corelationWindowX"));
	m_nCorWinY = Convert::getInt(_xmlpf::read_element(params, "corelationWindowY"));
	m_nLSWinX = Convert::getInt(_xmlpf::read_element(params, "LSCorelationWindowX"));
	m_nLSWinY = Convert::getInt(_xmlpf::read_element(params, "LSCorelationWindowY"));
	m_ninterval = Convert::getInt(_xmlpf::read_element(params, "pointDenseX"));

	m_nSearchCol = Convert::getInt(_xmlpf::read_element(params, "searchRangeX"));
	m_nSearchRow = Convert::getInt(_xmlpf::read_element(params, "searchRangeY"));
	m_nCoef = Convert::getDouble(_xmlpf::read_element(params, "thresholdCoef"));
	m_nSampleDistance=Convert::getInt(_xmlpf::read_element(params, "sampleShift"));
	m_nLineDistance=Convert::getInt(_xmlpf::read_element(params, "lineShift"));
	m_nSampleBegin=Convert::getInt(_xmlpf::read_element(params,"sampleBegin"));
	m_nSampleEnd=Convert::getInt(_xmlpf::read_element(params,"sampleEnd"));
	m_nLineBegin=Convert::getInt(_xmlpf::read_element(params,"lineBegin"));
	m_nLineEnd=Convert::getInt(_xmlpf::read_element(params,"lineEnd"));

	TiXmlElement *output = root->FirstChildElement("output");
	if (output == NULL)
		return false;
	//m_strOutPath = _xmlpf::read_element(output, "outpathname");
	m_strtmppathname= _xmlpf::read_element(output, "outPathName");


	for (int i=0; i<m_nImageNum; i++)
	{

		char szinputfile[256];	
		char szreferfile[256];
		char szoutfile[256];
		sprintf(szinputfile,"%s-%d.tiff",m_strInputImgPathName.c_str(),i+m_nFirstNum);
		m_strInputImg = szinputfile;
		sprintf(szreferfile,"%s-%d.tiff",m_strInputImgPathName.c_str(),i+m_nFirstNum+1);
		m_strReferImg = szreferfile;
		sprintf(szoutfile,"%s\\%d%d",m_strtmppathname.c_str(),i+m_nFirstNum,i+m_nFirstNum+1);
		m_strOutPath = szoutfile;

		char sztimefile[256];
        sprintf(sztimefile,"%s-%d.IT",m_strInputImgPathName.c_str(),i+m_nFirstNum);
		m_nImgTimeFile = sztimefile;


fprintf(stdout, "Images %d and %d begin sift matching..\n",i+m_nFirstNum,i+m_nFirstNum+1);
		bret=updateDistance();

if (bret) {
        fprintf(stdout, "sift matching of images %d and %d was successful\n",i+m_nFirstNum,i+m_nFirstNum+1);
    } else {
        fprintf(stderr, "sift matching failed for images %d and %d \n",i+m_nFirstNum,i+m_nFirstNum+1);
    }
		
fprintf(stdout, "Images %d and %d begin LSM matching..\n",i+m_nFirstNum,i+m_nFirstNum+1);
        bret= DoParallaxCheck();

if (bret) {
        fprintf(stdout, "LSM matching of images %d and %d was successful.\n",i+m_nFirstNum,i+m_nFirstNum+1);
    } else {
        fprintf(stderr, "LSM matching failed for images %d and %d.\n",i+m_nFirstNum,i+m_nFirstNum+1);
    }

	}

	return bret;

}

bool CImageMatching::DoParallaxCheck()
{

	GDALDataType gdt;
	GDALDataset *pDS1 = NULL;
	GDALDataset *pDS2 = NULL;
	GDALAllRegister();

	string strInputImg = m_strInputImg;
	string strReferImg = m_strReferImg; 

	pDS1 = (GDALDataset*)GDALOpen(strInputImg.c_str(), GA_ReadOnly);
	if(pDS1 != NULL)
	{
		gdt = pDS1->GetRasterBand(1)->GetRasterDataType();

		if (gdt == GDT_Byte)
		{
			pDS2 = (GDALDataset*)GDALOpen(strReferImg.c_str(), GA_ReadOnly);				

			if (pDS2 !=NULL)
			{
				GenerateParallaxImage<unsigned char>(pDS1,pDS2,gdt);
			}

		}
		else if (gdt == GDT_UInt16)
		{

			pDS2 = (GDALDataset*)GDALOpen(strReferImg.c_str(), GA_ReadOnly);

			if (pDS2 !=NULL)
			{
				GenerateParallaxImage<unsigned short>(pDS1,pDS2,gdt);
			}
		}	
		else if (gdt == GDT_Int16)
		{
			pDS2 = (GDALDataset*)GDALOpen(strReferImg.c_str(), GA_ReadOnly);

			if (pDS2 !=NULL)
			{
				GenerateParallaxImage<unsigned short>(pDS1,pDS2,gdt);
			}

		}

	}

	if(pDS1 != NULL)
	{
		GDALClose(pDS1);	
		pDS1 = NULL;
	}
	if(pDS2 != NULL)
	{
		GDALClose(pDS2);	
		pDS2 = NULL;
	}


	return true;
}


template<typename T>
bool CImageMatching::GenerateParallaxImage(GDALDataset* pDs1,GDALDataset* pDs2,GDALDataType gdt)
{

	bool bret ;
	bret = false;

	int lWidth = pDs1->GetRasterXSize();
	int lHeight = pDs1->GetRasterYSize();
	int nBands = pDs1->GetRasterCount();

	int rWidth = pDs2->GetRasterXSize();
	int rHeight = pDs2->GetRasterYSize();

	m_nInWidth = lWidth;
	m_nInHeight = lHeight;
	m_nReWidth = rWidth;
	m_nReHeight = rHeight;

	int i,j;

	int CorWinx = m_nCorWinX;	
	int CorWiny = m_nCorWinY;
	int LSWinx =m_nLSWinX ;
	int LSWiny = m_nLSWinY;

	int interval = m_ninterval;

	if (m_nSampleBegin<0|| m_nSampleBegin>lWidth)
	{
		m_nSampleBegin = 0;
	}
	if (m_nSampleEnd>lWidth||m_nSampleEnd<=0)
	{
		m_nSampleEnd=lWidth;
	}
	double oriSrbegin,oriLrbegin,oriSrend,oriLrend;
	if (m_nSampleDistance>0)
	{
		oriSrbegin=m_nSampleBegin-m_nSampleDistance;
		oriSrend = m_nSampleEnd-m_nSampleDistance;
		if (oriSrbegin<0||oriSrbegin>rWidth)
		{
			m_nSampleBegin=m_nSampleDistance;
		}		
		if (oriSrend<0||oriSrend>rWidth)
		{
			m_nSampleEnd=(lWidth<(rWidth+m_nSampleDistance))?lWidth:(rWidth+m_nSampleDistance);
		}
	}
	else if(m_nSampleDistance<0)
	{
		oriSrbegin=m_nSampleBegin-m_nSampleDistance;
		oriSrend=m_nSampleEnd-m_nSampleDistance;
		if (oriSrbegin>rWidth||oriSrbegin<0)
		{
			m_nSampleBegin=0;
		}
		if (oriSrend<0||oriSrend>rWidth)
		{
			m_nSampleEnd=(lWidth<(rWidth+m_nSampleDistance))?lWidth:(rWidth+m_nSampleDistance);
		}
	}

	if (m_nLineBegin<0|| m_nLineBegin>lHeight)
	{
		m_nLineBegin = 0;
	}
	if (m_nLineEnd>lHeight||m_nLineEnd<=0)
	{
		m_nLineEnd=lHeight;
	}

	if (m_nLineDistance>0)
	{
		oriLrbegin=m_nLineBegin-m_nLineDistance;
		oriLrend = m_nLineEnd-m_nLineDistance;
		if (oriLrbegin<0||oriLrbegin>rHeight)
		{
			m_nLineBegin=m_nLineDistance;
		}		
		if (oriLrend<0||oriLrend>rHeight)
		{
			m_nLineEnd=(lHeight<(rHeight+m_nLineDistance))?lHeight:(rHeight+m_nLineDistance);
		}
	}
	else if(m_nLineDistance<0)
	{
		oriLrbegin=m_nLineBegin-m_nLineDistance;
		oriLrend = m_nLineEnd-m_nLineDistance;
		if (oriLrbegin>rHeight||oriLrbegin<0)
		{
			m_nLineBegin=0;
		}
		if (oriLrend<0||oriLrend>rHeight)
		{
			m_nLineEnd=(lHeight<(rHeight+m_nLineDistance))?lHeight:(rHeight+m_nLineDistance);
		}
	}
	

	m_xcnt =(m_nSampleEnd-m_nSampleBegin-2*CorWinx)/m_sizeX;//x方向，列


	m_ycnt = (m_nLineEnd-m_nLineBegin-2*CorWiny)/m_sizeY;//y方向，行


	int nImgUnit = m_sizeX/(interval+1);

	int nImgWidth = nImgUnit*m_xcnt;

	int nImgHeight = m_sizeY*m_ycnt;

	
	char zchr[250];
	sprintf(zchr,"%s_sample.tiff",m_strOutPath.c_str());
	string strImageFile=zchr;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_line.tiff",m_strOutPath.c_str());
	string strImageFile2=zchr;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_sample-rpc.tiff",m_strOutPath.c_str());
	string strImageFile3=zchr;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_line-rpc.tiff",m_strOutPath.c_str());
	string strImageFile4=zchr;

	string strpointsresults;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_point.txt",m_strOutPath.c_str());
	strpointsresults=zchr;





	GDALDriver *poDriver = NULL;
	GDALDataset *pImgOut = NULL;

	GDALDriver *poDriver2 = NULL;
	GDALDataset *pImgOut2 = NULL;
	GDALAllRegister();

	GDALDataType newgdt =  GDT_Float64;

	poDriver = GetGDALDriverManager()->GetDriverByName("GTIFF");
	if(poDriver != NULL)
	{
		pImgOut = poDriver->Create(strImageFile.c_str(), nImgWidth,nImgHeight, 1, newgdt, NULL);
	}
	poDriver2 = GetGDALDriverManager()->GetDriverByName("GTIFF");
	if(poDriver2 != NULL)
	{
		pImgOut2 = poDriver2->Create(strImageFile2.c_str(), nImgWidth,nImgHeight, 1, newgdt, NULL);
	}



	double originSample = m_nSampleBegin+CorWinx;
	double endSample = m_nSampleEnd-CorWinx;
	double originLine = m_nLineBegin+CorWiny;	
	double endLine = m_nLineEnd-CorWinx;
	//开始分块读取文件，进行逐点匹配
	for (i=0; i<m_ycnt; i++)
	{
		for (j=0; j<m_xcnt; j++)
		{
			//影像读入起点
			double sample1,line1;
			double sample2,line2;
			//line1=originLine+(m_sizeY-CorWiny+1)*i-CorWiny/2;
			line1=originLine+m_sizeY*i-CorWiny;
			line2=line1-m_nLineDistance;
			//sample1=originSample+(m_sizeX-CorWinx+1)*j-CorWinx/2;
			sample1=originSample+m_sizeX*j-CorWinx;
			sample2=sample1-m_nSampleDistance;
		
			int m_sizeXex=m_sizeX+2*CorWinx;
			int m_sizeYex=m_sizeY+2*CorWiny;
			T *pSource = new T[m_sizeXex*m_sizeYex];
			T *pDest = new T[m_sizeXex*m_sizeYex];
			memset(pSource,0,m_sizeXex*m_sizeYex*sizeof(T));
			memset(pDest,0,m_sizeXex*m_sizeYex*sizeof(T));
			pDs1->GetRasterBand(1)->RasterIO(GF_Read, sample1, line1, m_sizeXex, m_sizeYex, pSource, m_sizeXex, m_sizeYex, gdt, 0, 0);
			pDs2->GetRasterBand(1)->RasterIO(GF_Read, sample2, line2, m_sizeXex, m_sizeYex, pDest, m_sizeXex, m_sizeYex, gdt, 0, 0);

			//存放样本点配准误差
			double *nvx=new double [nImgUnit*m_sizeY];
			double *nvy = new double [nImgUnit*m_sizeY];
			memset(nvx,0,sizeof(double)*nImgUnit*m_sizeY);
			memset(nvy,0,sizeof(double)*nImgUnit*m_sizeY);

			int m,n;				

			for (m=0;m<m_sizeY;m++)
			{

				//#pragma  omp parallel for 
				for(n=0;n<m_sizeX;n +=interval+1)
				{
					//if (n==m_sizeX-CorWinx)
					//{
					//	n=m_sizeX-CorWinx;
					//}
					//int opmnb = omp_get_num_threads();
					//int ompno = omp_get_thread_num();
					//string strmessage;
					//char szmm[250];
					//sprintf(szmm, "The thread no. is %d of %d",ompno,opmnb);
					//MessageBox(szmm);

					int nxHD,nyHD;
					int nxDMatch,nyDMatch;
					double nxSSub=0; double nySSub=0;
					double nxDSub=0; double nyDSub=0;
					double coef = m_nCoef;
					double coeflsm =m_nCoef;
					double a[6]={0};								
					//nxHD=m+CorWiny/2,nyHD=n+CorWinx/2;
	                nxHD=m+CorWiny,nyHD=n+CorWinx;
					int nSearchRow=m_nSearchRow;
					int nSearchCol = m_nSearchCol;

				    if (CorreMatch(pSource,m_sizeXex,m_sizeYex,pDest,m_sizeXex,m_sizeYex,CorWinx,CorWiny,coef,nSearchRow,nSearchCol,
							nxHD,nyHD,nxHD,nyHD,nxDMatch,nyDMatch))
					{
	
					 if (m_strSubpix=="LSM")
						{
							coeflsm=m_nCoef;
							if (LoadLSMMatch(pSource,m_sizeXex,m_sizeYex,pDest,m_sizeXex,m_sizeYex,LSWinx,LSWiny,coeflsm,
								nxHD,nyHD,nxDMatch,nyDMatch,nxSSub,nySSub,nxDSub,nyDSub,a,m_bcheck))
							{
								double cenX = nyDMatch-LSWinx/2+a[0]+a[1]*(LSWinx/2)+a[2]*(LSWiny/2);
								double cenY = nxDMatch-LSWiny/2+a[3]+a[4]*(LSWinx/2)+a[5]*(LSWiny/2);

								nvx[nImgUnit*m+n/(interval+1)]= nyHD-cenX;
								nvy[nImgUnit*m+n/(interval+1)] = nxHD-cenY;

								if (isnan(nvx[nImgUnit*m+n/(interval+1)]))
								{
									nvx[nImgUnit*m+n/(interval+1)]=-9999.00;
									nvy[nImgUnit*m+n/(interval+1)]=-9999.00;
								}

						}			
							else
							{

								nvx[nImgUnit*m+n/(interval+1)] = -9999.00;
								nvy[nImgUnit*m+n/(interval+1)]= -9999.00;

							}
						}
					}
					else 
					{
						nvx[nImgUnit*m+n/(interval+1)] = -9999.00;
						nvy[nImgUnit*m+n/(interval+1)] = -9999.00;
					}
				}
			}

			if(poDriver != NULL)
			{
				pImgOut->GetRasterBand(1)->RasterIO(GF_Write,  nImgUnit*j, m_sizeY*i,nImgUnit, m_sizeY, nvx, nImgUnit, m_sizeY, newgdt, 0, 0);
			}

			if(poDriver2 != NULL)
			{
				pImgOut2->GetRasterBand(1)->RasterIO(GF_Write,  nImgUnit*j, m_sizeY*i,nImgUnit, m_sizeY, nvy, nImgUnit, m_sizeY, newgdt, 0, 0);

			}

			delete []pSource; pSource = NULL;
			delete []pDest;  pDest = NULL;
			delete []nvx;			nvx = NULL;
			delete []nvy;			nvy=NULL;

		}
	}


	GDALClose(pImgOut);
	GDALClose(pImgOut2);


	//计算每一行的误差
	char zchrpaverVx[1000];
	char zchrpaverVy[1000];	

	sprintf(zchrpaverVx,"%s_averVx.txt",m_strOutPath.c_str());
	sprintf(zchrpaverVy,"%s_averVy.txt",m_strOutPath.c_str());
	string straverVx = zchrpaverVx;
	string straverVy =  zchrpaverVy;

	AnalyzeParallaxImage(strImageFile,straverVx);
	AnalyzeParallaxImage(strImageFile2,straverVy);

	//统计每一行的平均值、中误差、标准差、最大值、最小值，并根据阈值剔除粗差，得到新的误差图
	//重新计算每一行的平均值，输出原始图像的255拉伸图
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_sample-er.tiff",m_strOutPath.c_str());
	string strERImageFile=zchr;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_line-er.tiff",m_strOutPath.c_str());
	string strERImageFile2=zchr;

	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_sample-255.tiff",m_strOutPath.c_str());
	string str255ImageFile=zchr;
	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_line-255.tiff",m_strOutPath.c_str());
	string str255ImageFile2=zchr;

	memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_anaVx.txt",m_strOutPath.c_str());
	string stranaVx = zchr;
    memset(zchr,0,sizeof(char)*250);
	sprintf(zchr,"%s_anaVy.txt",m_strOutPath.c_str());
	string stranaVy =  zchr;

	AnalyzeParallaxImage(strImageFile,strERImageFile,str255ImageFile,stranaVx);
	AnalyzeParallaxImage(strImageFile2,strERImageFile2,str255ImageFile2,stranaVy);

	bret = true;
	return bret;

}

bool CImageMatching::SetAnalysisPara(double sigma,int winy)
{

	bool bret=false;
	m_nsigma=sigma;
	m_nCorWinY=winy;
	bret=true;
	return bret;

}


bool CImageMatching::AnalyzeParallaxImage(string paraimg,string outimg, string stretchimg,string restxt)
{
	bool bret;
	bret = false;

	GDALDataType gdt;
	GDALDataset *pDS = NULL;
	GDALAllRegister();
	pDS = (GDALDataset*)GDALOpen(paraimg.c_str(), GA_ReadOnly);
	gdt = pDS->GetRasterBand(1)->GetRasterDataType();
	//int nImgWidth = pDS->GetRasterXSize();
	//int nImgHeight = pDS->GetRasterYSize();
	//FILE *pfaver=fopen(restxt.c_str(),"w");
	//fprintf(pfaver,"No.\tNumber\tAverage\tRMSE\tSTD\tMax\tMin\n");
	if (gdt==GDT_Byte)
		bret=ParallaxImageAnalysis<unsigned char>(pDS,gdt,outimg,stretchimg,restxt);
	else if (gdt==GDT_UInt16)
		bret=ParallaxImageAnalysis<unsigned short>(pDS,gdt,outimg,stretchimg,restxt);
	else if (gdt==GDT_Float32)
		bret=ParallaxImageAnalysis<float>(pDS,gdt,outimg,stretchimg,restxt);
	else if (gdt == GDT_Float64)
		bret=ParallaxImageAnalysis<double>(pDS,gdt,outimg,stretchimg,restxt);

	return bret;

}

template<typename T>
bool CImageMatching::ParallaxImageAnalysis(GDALDataset* pDS,GDALDataType gdt,string outimg, string stretchimg,string strOutfileName)
{

    bool bret = false;
   
	//读时间文件
	FILE *pftime = fopen(m_nImgTimeFile.c_str(),"r");
	int nImgNum;
	double fBeginTime;
	double fInteTime;
	fscanf(pftime,"%d%lf%lf",&nImgNum,&fBeginTime,&fInteTime);
	fclose(pftime);

	FILE *pfaver=fopen(strOutfileName.c_str(),"w");
	//fprintf(pfaver,"No.\tNumber\tAverage\tRMSE\tSTD\tMax\tMin\n");

	int nImgWidth = pDS->GetRasterXSize();
	int nImgHeight = pDS->GetRasterYSize();

//粗差剔除后图像
	string strImageFile=outimg;

	GDALDriver *poDriver = NULL;
	GDALDataset *pImgOut = NULL;
	GDALAllRegister();

	poDriver = GetGDALDriverManager()->GetDriverByName("GTIFF");
	pImgOut = poDriver->Create(strImageFile.c_str(), nImgWidth, nImgHeight, 1, gdt, NULL);

	double trmse=0;
	double taver = 0;
	double tmax =-10000;
	double tmin = 10000;
	double tabsmax = 0;
	double tabsmin = 10000;
	double tff=0;


	int i,j;
	for (i=0;i<nImgHeight;i++)
	{
		T *Lv=new T [nImgWidth];
		memset(Lv,0,sizeof(T)*nImgWidth);
		T *LvLe=new T[nImgWidth];
		memset(LvLe,0,sizeof(T)*(nImgWidth));
		pDS->GetRasterBand(1)->RasterIO(GF_Read, 0, i, nImgWidth, 1, Lv, nImgWidth, 1, gdt, 0, 0);
		double aver= 0;
		double max = -100000;
		double min  =100000;
		double rmse = 0;
		double std=0;
		int ff = 0;
		//#pragma  omp parallel for reduction(+:ff,aver)
		for (j=0;j<nImgWidth;j++)
		{

			if (Lv[j]!=-9999.00)
			{
				//读入这一行的平均值，中误差、最小、最大统计
				aver+= Lv[j];
				rmse+=Lv[j]*Lv[j];
				ff++;
				if (Lv[j]<min)		
					min=Lv[j];
				if (Lv[j]>max)
					max=Lv[j];
               //整幅影像的平均值，中误差、最小、最大统计
				taver+= Lv[j];
				trmse+=Lv[j]*Lv[j];
				tff++;
				if (Lv[j]<tmin)		
					tmin=Lv[j];
				if (Lv[j]>tmax)
					tmax=Lv[j];
				if (fabs((double)Lv[j])<tabsmin)
					tabsmin = fabs((double)Lv[j]);
				if (fabs((double)Lv[j])>tabsmax)
					tabsmax = fabs((double)Lv[j]);
			}		
		}
		if (ff>0)
		{
			aver = aver/ff;
			rmse = sqrt(rmse/ff);
			int m;
			for (m=0;m<nImgWidth;m++)
			{
				if (Lv[m]!=-9999.00)		
					std+=(Lv[m]-aver)*(Lv[m]-aver);
			}
			std = sqrt(std/ff);

			for (m=0;m<nImgWidth;m++)
			{
	
				if (Lv[m]!=-9999.00&&Lv[m]>aver -m_nsigma*std && Lv[m]<aver+m_nsigma*std&&abs(Lv[m])<2.5)
					LvLe[m]=Lv[m];
				else 
					LvLe[m]= -9999.00;	
			}
		}	
		else
		{
			int m;
			for (m=0;m<nImgWidth;m++)
			{
				LvLe[m]=-9999.00;
			}
		}

		fprintf(pfaver,"%d\t%lf\t%d\t%lf\t%lf\t%lf\t%lf\t%lf\n",i+m_nCorWinY,(i+m_nCorWinY)*fInteTime+fBeginTime,ff,aver,rmse,std,max,min);
		//fprintf(pfaver,"%d\t%d\t%lf\t%lf\t%lf\t%lf\t%lf\n",i+m_nCorWinY,ff,aver,rmse,std,max,min);  
		pImgOut->GetRasterBand(1)->RasterIO(GF_Write, 0, i, nImgWidth, 1, LvLe, nImgWidth, 1, gdt, 0, 0);
		delete []Lv; Lv = NULL;
		delete []LvLe; LvLe=NULL;
	}

	taver = taver/tff;
	trmse = sqrt(trmse/tff);
    double tstd = 0;

	fclose(pfaver);

	if (pImgOut != NULL)
	{
		GDALClose(pImgOut);
		pImgOut=NULL;
	}
	else
		return bret;


	bret =true;
	return bret;
}

bool CImageMatching::AnalyzeParallaxImage(string paraimg,string restxt)
{
	bool bret;
	bret = false;

	GDALDataType gdt;
	GDALDataset *pDS = NULL;
	GDALAllRegister();
	pDS = (GDALDataset*)GDALOpen(paraimg.c_str(), GA_ReadOnly);
	gdt = pDS->GetRasterBand(1)->GetRasterDataType();
 	int nImgWidth = pDS->GetRasterXSize();
	int nImgHeight = pDS->GetRasterYSize();

	FILE *pfaver=fopen(restxt.c_str(),"w");

	int i,j;
	for (i=0;i<nImgHeight;i++)
	{
		//if (i==63)
		//{
		//	i=63;
		//}
		if (gdt==GDT_Byte)
		{
			unsigned char *Lv=new unsigned char [nImgWidth];
			memset(Lv,0,sizeof(unsigned char)*nImgWidth);
			pDS->GetRasterBand(1)->RasterIO(GF_Read, 0, i, nImgWidth, 1, Lv, nImgWidth, 1, gdt, 0, 0);
			double aver= 0;
			int ff = 0;
			if (ErrorCalculator(Lv,nImgWidth,aver,ff))
			{
				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);

			}
			else
			{
				continue;
			}

////#pragma  omp parallel for reduction(+:ff,aver)
//			for (j=0;j<nImgWidth;j++)
//			{
//				//int opmnb = omp_get_num_threads();
//				//int ompno = omp_get_thread_num();
//				//string strmessage;
//				//char szmm[250];
//				//sprintf(szmm, "The thread no. is %d of %d",ompno,opmnb);
//				//MessageBox(szmm);
//
//				if (Lv[j]!=-9999.00   )
//				{
//					aver+= Lv[j];
//					ff++;
//				}		
//			}
//			if (ff==0)
//			{
//				continue;
//			}
//			else
//			{
//				aver = aver/ff;
//				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);
//
//			}

			delete []Lv; Lv = NULL;
		}
		else if (gdt==GDT_UInt16)
		{
			unsigned short *Lv=new unsigned short [nImgWidth];
			memset(Lv,0,sizeof(unsigned short)*nImgWidth);
			pDS->GetRasterBand(1)->RasterIO(GF_Read, 0, i, nImgWidth, 1, Lv, nImgWidth, 1, gdt, 0, 0);
			double aver= 0;
			int ff = 0;
			if (ErrorCalculator(Lv,nImgWidth,aver,ff))
			{
				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);

			}
			else
			{
				continue;
			}
////#pragma  omp parallel for reduction(+:ff,aver)
//			for (j=0;j<nImgWidth;j++)
//			{
//				if (Lv[j]!=-9999.00   )
//				{
//					aver+= Lv[j];
//					ff++;
//				}		
//			}
//			if (ff==0)
//			{
//				continue;
//			}
//			else
//			{
//				aver = aver/ff;
//				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);
//			}

			delete []Lv; Lv = NULL;
		}
		else if (gdt==GDT_Float32)
		{
			float *Lv=new float [nImgWidth];
			memset(Lv,0,sizeof(float)*nImgWidth);
			pDS->GetRasterBand(1)->RasterIO(GF_Read, 0, i, nImgWidth, 1, Lv, nImgWidth, 1, gdt, 0, 0);
			double aver= 0;
			int ff = 0;
			if (ErrorCalculator(Lv,nImgWidth,aver,ff))
			{
				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);

			}
			else
			{
				continue;
			}
////#pragma  omp parallel for reduction(+:ff,aver)
//			for (j=0;j<nImgWidth;j++)
//			{
//				if (Lv[j]!=-9999.00   )
//				{
//					aver+= Lv[j];
//					ff++;
//				}		
//			}
//			if (ff==0)
//			{
//				continue;
//			}
//			else
//			{
//				aver = aver/ff;
//				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);
//			}

			delete []Lv; Lv = NULL;
		}
		else if (gdt == GDT_Float64)
		{
			double *Lv=new double [nImgWidth];
			memset(Lv,0,sizeof(double)*nImgWidth);
			pDS->GetRasterBand(1)->RasterIO(GF_Read, 0, i, nImgWidth, 1, Lv, nImgWidth, 1, gdt, 0, 0);
			double aver= 0;
			int ff = 0;
			if (ErrorCalculator(Lv,nImgWidth,m_nsigma,aver,ff))
			{
				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);

			}
			else
			{
				continue;
			}
////#pragma  omp parallel for reduction(+:ff,aver)
//			for (j=0;j<nImgWidth;j++)
//			{
//				if (Lv[j]!=-9999.00   )
//				{
//					aver+= Lv[j];
//					ff++;
//				}		
//			}
//			if (ff==0)
//			{
//				continue;
//			}
//			else
//			{
//				aver = aver/ff;
//				fprintf(pfaver,"%d\t%d\t%lf\n",i,ff,aver);
//			}

			delete []Lv; Lv = NULL;
		}
	
	}

	if(pDS != NULL)
	{
		GDALClose(pDS);	
		pDS = NULL;
	}
	fclose(pfaver);


	bret = true;
	return bret;

}


template<typename T>
bool CImageMatching::ErrorCalculator(T * Lv, int width, double sigma,double &aver,int &ff)
{	
	bool bret;
    bret = false;
	aver=0;
    ff=0;
	int j;

	vector<T> vecLv;
	for (j=0;j<width;j++)
	{
		if (Lv[j]!=-9999.00   )
		{
			vecLv.push_back(Lv[j]);
			aver+= Lv[j];
			ff++;
		}		
	}
	if (ff==0)
	{
		return bret;
	}
	else
	{
		aver=aver/ff;
		ff=vecLv.size(); //对比一下

		double *vv=new double[ff];
		memset(vv,0,sizeof(double)*ff);
		double rmse=0;

		for (j=0;j<ff;j++)
		{
			vv[j]=vecLv.at(j)-aver;
			rmse+=vv[j]*vv[j];

		}
		rmse=sqrt(rmse/ff);

		int ff2=0;
		double aver2=0;
		for (j=0;j<ff;j++)
		{
			if (fabs(vecLv.at(j)-aver)<=sigma*rmse)
			{
				aver2+=vecLv.at(j);
				ff2++;
			}
		}

		aver2=aver2/ff2;
		aver=aver2;
		ff=ff2;

		delete []vv; vv=NULL;

		bret=true;
		return bret;
	}

}


template<typename T>
bool CImageMatching::ErrorCalculator(T * Lv, int width, double &aver,int &ff)
{	
	bool bret;
	bret = false;
	aver=0;
	ff=0;
	int j;

	vector<T> vecLv;
	for (j=0;j<width;j++)
	{
		if (Lv[j]!=-9999.00   )
		{
			vecLv.push_back(Lv[j]);
			aver+= Lv[j];
			ff++;
		}		
	}
	if (ff==0)
	{
		return bret;
	}
	else
	{
		aver=aver/ff;
		ff=vecLv.size(); //对比一下

		double *vv=new double[ff];
		memset(vv,0,sizeof(double)*ff);
		double rmse=0;

		for (j=0;j<ff;j++)
		{
			vv[j]=vecLv.at(j)-aver;
			rmse+=vv[j]*vv[j];

		}
		rmse=sqrt(rmse/ff);

		delete []vv; vv=NULL;

		bret=true;
		return bret;
	}

}


string CImageMatching::GenerateResultFilePath(string strInputPath, string strReferPath)
{
	string strRe;
	char szoutfile[256];
	string strInputName;
	string strReferName;
	string strFilePath;
	strFilePath = _FUN::getFileDirectory(strInputPath);
	strInputName = _FUN::getName(strInputPath);
	strReferName = _FUN::getName(strReferPath);
	sprintf(szoutfile,"%s%s_%s.txt",strFilePath.c_str(),strInputName.c_str(),strReferName.c_str());
	strRe = szoutfile;
	return strRe;

}

string CImageMatching::GenerateResultFilePath(string strInputPath, int nInputBand,int nReferBand)
{
	string strRe;
	char szoutfile[256];
	string strInputName;
	string strFilePath;
	strFilePath = _FUN::getFileDirectory(strInputPath);
	//strFilePath = "D:\\zy_mux\\testresult\\";
	strInputName = _FUN::getName(strInputPath);
	sprintf(szoutfile,"%s%s_%d-%d.txt",strFilePath.c_str(),strInputName.c_str(),nInputBand,nReferBand);
	strRe = szoutfile;
	return strRe;

}


template<typename T>
bool CorreMatch(T *pSource,int nSWidth,int nSHeight, T *pDest, int nDWidth,int nDHeight,int nWinx,int nWiny, double &coef,int nSearchCol,int m_nSearchRow,
				int xOri,int yOri,int xDini,int yDini,int &xDMatch,int &yDMatch)
{
	bool bret;
	bret = false;
	int i=xOri;
	int j=yOri;
	if(i<nWiny/2 || i>nSHeight-nWiny/2-1 || j<nWinx/2|| j>nSWidth-nWinx/2-1)
		return bret;
	T *pl=new T[nWinx*nWiny];
	T *pr=new T[nWinx*nWiny];
	memset(pl,0,sizeof(T)*nWinx*nWiny);
	memset(pr,0,sizeof(T)*nWinx*nWiny);
	//for(int a=0;a<count;a++)
	//{
		double rou_max=0.0;
		int mark_x=0;
		int mark_y=0;

		//m_nWinx*m_nWiny 的窗口

		int flag=0;
		int m;
		int n;
		for( m=0;m<nWiny;m++)
		{
			for(n=0;n<nWinx;n++)
			{
				*(pl+m*nWinx+n)=*(pSource+(i-nWiny/2+m)*nSWidth+(j-nWinx/2+n));
				if (*(pl+m*nWinx+n)==0)
				{
					flag++;
				}
			}

		}
		if (flag>nWinx*nWiny/2)
		{
			return bret;
		}


//在(i,j)八邻域找同名点
		int x,y;
		x = y = 0;
		for (x = xDini-m_nSearchRow;x <=xDini+m_nSearchRow ;x++)
		{
			if(x<nWiny/2|| x>nDHeight-nWiny/2 ) continue;

			for (y = yDini-nSearchCol; y<=yDini+nSearchCol; y++)
			{
				if(y<nWinx/2||y>nDWidth-nWinx/2) continue;
				for(m = 0;m < nWiny;m++)
					for(int n = 0;n<nWinx;n++)
						*(pr+m*nWinx+n)=*(pDest+(x-nWiny/2+m)*nDWidth+(y-nWinx/2+n));

				double v1,v2,v3,v4,v5;
				v1=v2=v3=v4=v5=0;

				int num = nWinx*nWiny;

				for(m=0;m<num;m++)
				{
					double t1=(*(pl+m)),t2=(*(pr+m));
					v1+=(t1*t2);
					v2+=t1;
					v3+=t2;
					v4+=(t1*t1);
					v5+=(t2*t2);
				}

				double rou=(v1-v2*v3/num)/sqrt((v4-v2*v2/num)*(v5-v3*v3/num));
				if (rou > rou_max)
				{
					rou_max = rou;
					mark_x = x;
					mark_y = y;
				}
			}
		}
		if (rou_max >= coef)
		{
			xDMatch = mark_x;
			yDMatch = mark_y;
			coef = rou_max;

			bret = true;
		}		

	delete []pl; pl = NULL;
	delete []pr; pr = NULL;

	return bret;
}

template<typename T>
bool LoadLSMMatch(T *pSource,int nSWidth,int nSHeight, T *pDest, int nDWidth,int nDHeight,int nWinx,int nWiny, double &coef,
				  int xSMatch,int ySMatch,int xDMatch,int yDMatch,double &xSSub,double &ySSub, double &xDSub,double &yDSub,double a[6],bool bcheck)
{
	
	//修改1xSMatch>nSHeight-nWiny/2-1-1|| xDMatch>nSHeight-nWiny/2-1-1
	if(xSMatch<nWiny/2 || xSMatch>nSHeight-nWiny/2-1 || ySMatch<nWinx/2|| ySMatch>nSWidth-nWinx/2-1||
		xDMatch<nWiny/2 +2|| xDMatch>nSHeight-nWiny/2-1-2 || yDMatch<nWinx/2+2|| yDMatch>nSWidth-nWinx/2-1-2)
		return false;

	LsMatchPara *nlsmPara = new LsMatchPara;
	(*nlsmPara).h0=0;
	(*nlsmPara).h1=0;
	(*nlsmPara).a0=0;
	(*nlsmPara).a1=0;
	(*nlsmPara).a2=0;
	(*nlsmPara).b0=0;
	(*nlsmPara).b1=0;
	(*nlsmPara).b2=0;

	int i=0;
// 	T *sp = new T;
// 	T *dp = new T;
	T *sp ;
	T *dp ;

	sp = pSource;
	dp = pDest;	


	int x = xSMatch;
	int y = ySMatch;
	int xr = xDMatch;
	int yr = yDMatch;

	sp = pSource+nSWidth*(x-nWiny/2)+y-nWinx/2;
	dp = pDest+nDWidth*(xr-nWiny/2)+yr-nWinx/2;

	int m,n;
	float ncoef = coef;
	float v = 0.0;
	CLSMatch lsm(nSWidth,nDWidth,nWinx,nWiny);
	//v = lsm.Match2D(pSource,pDest,ncoef,nlsmPara);
	if (nWiny==1)
	{
		v = lsm.Match10D(sp,dp,ncoef,nlsmPara);

	}
	else
	{
		v = lsm.Match2D(sp,dp,ncoef,nlsmPara);

	}
	/*		m_coef.push_back(coef);
	m_vv.push_back(v);*/
	a[0]=(*nlsmPara).a0;
	a[1] = (*nlsmPara).a1;
	a[2] = (*nlsmPara).a2;
	a[3]= (*nlsmPara).b0;
	a[4] = (*nlsmPara).b1;
	a[5] = (*nlsmPara).b2;
	//修改2 增加对解算系数的判断，系数没有变得情况下，认为最小二乘失败
	if(a[0]==0 && a[1]==1 && a[2]==0 && a[3]==0 &&a [4]==0 && a[5]==1 && ncoef<= coef)
	{
		return false;
	}
//是否需要计算匹配窗口灰度重心坐标 视差图不需要 
	if (bcheck == true)
	{
		coef = ncoef;
		//左影像特征点重心化
		T *gg = new T[(nWinx+2)*(nWiny+2)];		
		T *gwin,*gwin1,*gwin2;
		gwin = gg;
		//pSource = pSource - nSWidth -1;
		sp = pSource+nSWidth*(x-nWiny/2-1)+y-nWinx/2-1;
		for( m=-1; m<= nWiny; m++) //在原窗口基础上向外一个像素扩建一个窗口 存储到gwin中
		{
			for( n=-1; n<= nWinx; n++) 
				//*gwin++ = *pSource++;
				*gwin++ = *sp++;
			//pSource += nSWidth - nWinx - 2;//将m_pSource移至窗口下一行左端
			sp += nSWidth - nWinx - 2;
		}

		double gx = 0;
		double gy = 0;//窗口重心化坐标
		long xgx = 0, gx2 = 0, ygy = 0, gy2 = 0;
		gwin = gg+1;
		gwin1 = gg+nWinx+2;
		gwin2 = gwin1 +nWinx+2+1;
		for(m=0;m<nWiny;m++)
		{
			for (n=0;n<nWinx;n++)
			{
				xgx +=n*(gwin[2]-*gwin)*(gwin[2]-*gwin);
				gx2 +=(gwin[2]-*gwin)*(gwin[2]-*gwin);

				ygy +=m*(*gwin2-*gwin)*(*gwin2-*gwin);
				gy2 +=(*gwin2-*gwin)*(*gwin2-*gwin);

				gwin++;
				gwin1++;
				gwin2++;

			}
			gwin +=2;
			gwin1 +=2;
			gwin2 +=2;                        
		}
		gx = (double)xgx/gx2;
		gy = (double)ygy/gy2;

		//double xl,yl;//行，列
		//xl = (x-nWiny/2)+gy;
		//yl = (y-nWinx/2)+gx;
		//m_xSSubpix.push_back(xl);
		//m_ySSubpix.push_back(yl);
		xSSub = (x-nWiny/2)+gy;//行列
		ySSub = (y-nWinx/2)+gx;

		//右影像特征点位置
		//double xx = (*nlsmPara).a0+xl*(*nlsmPara).a1+yl*(*nlsmPara).a2;
		//double yy = (*nlsmPara).b0+xl*(*nlsmPara).b1+yl*(*nlsmPara).b2;
		//double xx = (x-nWiny/2)+(*nlsmPara).b0+gx*(*nlsmPara).b1+gy*(*nlsmPara).b2;//行
		//double yy = (y-nWinx/2)+(*nlsmPara).a0+gx*(*nlsmPara).a1+gy*(*nlsmPara).a2;//列
		//m_xDSubpix.push_back(xx);
		//m_yDSubpix.push_back(yy);

		xDSub = (xr-nWiny/2)+(*nlsmPara).b0+gx*(*nlsmPara).b1+gy*(*nlsmPara).b2;//行
		yDSub = (yr-nWinx/2)+(*nlsmPara).a0+gx*(*nlsmPara).a1+gy*(*nlsmPara).a2;//列

		delete []gg; gg=NULL;

	}


	if (nlsmPara!=NULL)
	{
		delete []nlsmPara; nlsmPara = NULL;
	}

	return true;

}

bool CImageMatching::updateDistance()
{	
	bool bret;
	char szcommand[500];
	string strsiftpoints;
	string strsiftpointimg;
	char szoutfile[100];
	string strcommand;

	sprintf(szoutfile,"%ssifpoint.txt",m_strOutPath.c_str());
	strsiftpoints=szoutfile;
	memset(szoutfile,0,sizeof(char)*100);
	sprintf(szoutfile,"%ssiftpointimg.png",m_strOutPath.c_str());
	strsiftpointimg=szoutfile;

	//D:\\ZY\\codecheck\\bin\\debug\\//
	string strexepath;
	char szPath[512] = {0};
	GetModuleFileName(NULL, szPath, sizeof(szPath)-1);

	strexepath=szPath;
	string strexepathex;
	strexepathex= _FUN::getFileDirectory(strexepath);

	sprintf(szcommand,"%s\\sifttest.exe %s %s %s %s",strexepathex.c_str(),m_strInputImg.c_str(),m_strReferImg.c_str(),strsiftpoints.c_str(),strsiftpointimg.c_str());
	strcommand=szcommand;

	if (!system(strcommand.c_str()))
	{
		bret=DoEstimateShift(strsiftpoints);

	}
	else
	{
		bret=false;
	}

	return bret;

}


bool CImageMatching::DoEstimateShift(string fpoints)
{
	bool bret;
	FILE *pf=fopen(fpoints.c_str(),"r");
	int num=0;
	fscanf(pf,"%d",&num);
	int *ncount=new int[num];
	memset(ncount,0,num*sizeof(int));
	int *x1=new int[num];
	memset(x1,0,num*sizeof(int));
	int *y1=new int[num];
	memset(y1,0,num*sizeof(int));
	int *x2=new int[num];
	memset(x2,0,num*sizeof(int));
	int *y2=new int[num];
	memset(y2,0,num*sizeof(int));

	int *dx=new int[num];
	memset(dx,0,sizeof(int)*num);
	int *dy=new int[num];
	memset(dy,0,sizeof(int)*num);

	double dxaver=0;
	double dyaver=0;


	for (int i=0;i<num;i++)
	{
		fscanf(pf,"%d%d%d%d%d",&ncount[i],&x1[i],&y1[i],&x2[i],&y2[i]);
		dx[i]=x1[i]-x2[i];
		dy[i]=y1[i]-y2[i];
		dxaver+=dx[i];
		dyaver+=dy[i];

	}
	fclose(pf);


	dxaver=dxaver/num;
	dyaver=dyaver/num;

	double dxsqrt=0;
	double dysqrt=0;

	for (int i=0;i<num;i++)
	{
		dxsqrt+=(dx[i]-dxaver)*(dx[i]-dxaver);
		dysqrt+=(dy[i]-dyaver)*(dy[i]-dyaver);

	}
	dxsqrt=sqrt(dxsqrt/num);
	dysqrt=sqrt(dysqrt/num);

	double dxaver2=0;
	double dyaver2=0;

	int num2=0;
	for (int i=0;i<num;i++)
	{
		if (dx[i]<dxaver+3*dxsqrt&&dx[i]>dxaver-3*dxsqrt&&dy[i]<dyaver+3*dysqrt&&dy[i]>dyaver-3*dysqrt)
		{
			dxaver2+=dx[i];
			dyaver2+=dy[i];
			num2++;
		}
	}

	dxaver2/=num2;
	dyaver2/=num2;

	m_nSampleDistance=int(dxaver2+0.5);
	m_nLineDistance=int(dyaver2+0.5);
fprintf(stderr, "SampleDistance=%d\tLineDistance=%d.\n",m_nSampleDistance,m_nLineDistance);
	delete []ncount; ncount=NULL;
	delete []dx; dx=NULL;
	delete []dy; dy=NULL;
	delete []x1; x1=NULL;
	delete []x2; x2=NULL;
	delete []y1; y1=NULL;
	delete []y2; y2=NULL;


	bret=true;
	return bret;


}






